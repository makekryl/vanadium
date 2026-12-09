#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <print>
#include <string>
#include <thread>

#include <argparse/argparse.hpp>

#include <vanadium/bin/Bootstrap.h>
#include <vanadium/core/Program.h>
#include <vanadium/lib/Arena.h>
#include <vanadium/lib/ColoredFmt.h>
#include <vanadium/lib/concurrency/TaskArena.h>
#include <vanadium/lint/Context.h>
#include <vanadium/lint/Linter.h>
#include <vanadium/lint/rules/NoEmpty.h>
#include <vanadium/lint/rules/NoTransitiveImports.h>
#include <vanadium/lint/rules/NoUnnecessaryValueof.h>
#include <vanadium/lint/rules/NoUnusedImports.h>
#include <vanadium/lint/rules/NoUnusedVars.h>
#include <vanadium/tooling/Filesystem.h>
#include <vanadium/tooling/Project.h>
#include <vanadium/tooling/ProjectSpecReader.h>
#include <vanadium/tooling/Solution.h>
#include <vanadium/tooling/impl/SystemFS.h>
#include <vanadium/version.h>

using namespace vanadium;

namespace {
void RegisterRules(lint::Linter& linter) {
  for (const auto* rule : {
           &lint::rules::NoEmpty,
           &lint::rules::NoUnusedVars,
           &lint::rules::NoUnusedImports,
           &lint::rules::NoUnnecessaryValueof,
           &lint::rules::NoTransitiveImports,
       }) {
    linter.RegisterRule(*rule);
  }
}

struct PartialToolsSection {
  std::optional<lint::LinterOptions> lint;
};

struct PartialManifest {
  std::optional<PartialToolsSection> tools{PartialToolsSection{}};
};

int main(int argc, char* argv[]) {
  std::uint32_t jobs{std::clamp(std::thread::hardware_concurrency(), 1U, 4U)};
  bool use_autofix{false};
  std::string solution_path;

  argparse::ArgumentParser ap("vanadium-tidy", bin::kVersion);
  ap.add_description("TTCN-3 source code static analyzer");
  //
  ap.add_argument("--fix").store_into(use_autofix).help("apply autofixes where possible");
  ap.add_argument("-j", "--parallel", "").store_into(jobs).help("maximum number of worker threads");
  //
  ap.add_argument("path").store_into(solution_path).help("solution directory path");

  //
  PARSE_CLI_ARGS_OR_EXIT(ap, argc, argv, 1);
  //

  lib::concurrency::TaskArena task_arena(jobs);

  const auto t_load_begin = std::chrono::steady_clock::now();
  auto solution = task_arena.Execute([&] {
    return tooling::Solution::Load(tooling::fs::Root<tooling::fs::SystemFS>(solution_path));
  });

  if (!solution) {
    std::println("{} {}", cfmt::format(cfmt::fg(cfmt::color::red) | cfmt::emphasis::bold, "error:"),
                 solution.error().String());
    return 2;
  }
  const auto& dir = solution->Directory();
  const auto t_load_end = std::chrono::steady_clock::now();

  //

  auto opts = solution->RootProject().ReadSpec<PartialManifest>()->tools->lint.value_or(lint::LinterOptions{});
  lint::Linter linter{std::move(opts)};
  RegisterRules(linter);

  //

  const auto t_lint_begin = std::chrono::steady_clock::now();

  bool had_file_write_failures{false};

  std::size_t total_problems = 0;
  std::size_t fixed_problems = 0;
  lib::Arena lint_arena;
  for (const auto& project : solution->Projects()) {
    if (!project.managed) {
      continue;
    }

    const auto& program = project.program;
    for (const auto& [virtual_path, sf] : program.Files()) {
      if (sf.path.ends_with(".asn")) {
        continue;
      }

      lint_arena.Reset();

      cfmt::print(cfmt::emphasis::underline | cfmt::emphasis::bold, "{}\n", dir.Join(sf.path));
      if (!sf.ast.errors.empty()) {
        std::println("\tFile has syntax errors");
        continue;
      }

      auto problems = linter.Lint(sf, lint_arena);
      if (use_autofix) {
        const auto initial_problems_count = problems.size();
        const auto fix_result = linter.Fix(sf, std::move(problems), lint_arena);
        if (!fix_result.has_value()) {
          std::println("{}", cfmt::format(cfmt::fg(cfmt::color::red) | cfmt::emphasis::bold,
                                          "failed to apply fixes to file {} after {} passes", sf.path,
                                          fix_result.error().passes));
          continue;
        }
        if (const auto& err = dir.WriteFile(sf.path, fix_result->new_source); err) {
          std::println(
              "{} {}",
              cfmt::format(cfmt::fg(cfmt::color::red) | cfmt::emphasis::bold, "failed to write to file {}:", sf.path),
              err->String());
          had_file_write_failures = true;
          continue;
        }
        fixed_problems += (fix_result->new_problems.size() >= initial_problems_count)
                              ? 0
                              : (initial_problems_count - fix_result->new_problems.size());
        problems = std::move(fix_result->new_problems);
      }
      for (const auto& problem : problems) {
        const auto&& loc = sf.ast.lines.Translate(problem.range.begin);
        std::print(" {}   {}   {}  {}\n",
                   cfmt::format(cfmt::fg(cfmt::color::black), "{:5}:{:<3}", loc.line + 1, loc.column + 1),
                   cfmt::format(cfmt::fg(cfmt::color::tomato), "error"), std::format("{:<60}", problem.description),
                   cfmt::format(cfmt::fg(cfmt::color::black), "{}", problem.reporter->name));
      }
      total_problems += problems.size();
    }
  }

  if (fixed_problems > 0) {
    cfmt::print(cfmt::emphasis::bold | cfmt::fg(cfmt::color::cornflower_blue), "\n ● Fixed {} problems\n",
                fixed_problems);
  }

  const bool has_problems = total_problems > 0;
  cfmt::print(cfmt::emphasis::bold | cfmt::fg(has_problems ? cfmt::color::tomato : cfmt::color::green), "\n {}  {}\n",
              has_problems ? "✘" : "✔",
              has_problems ? std::format("{} errors detected", total_problems) : "no problems found");

  cfmt::print(cfmt::fg(cfmt::color::cyan), "\n * Project loaded in {} ms with {} jobs\n\n",
              std::chrono::duration_cast<std::chrono::milliseconds>(t_load_end - t_load_begin).count(), jobs);
  const auto t_lint_end = std::chrono::steady_clock::now();
  cfmt::print(cfmt::fg(cfmt::color::cyan), "\n                         ({} ms)\n",
              std::chrono::duration_cast<std::chrono::milliseconds>(t_lint_end - t_lint_begin).count());

  if (had_file_write_failures) {
    return 2;
  }
  return has_problems ? 1 : 0;
}
}  // namespace

DEFINE_VANADIUM_ENTRYPOINT(main);
