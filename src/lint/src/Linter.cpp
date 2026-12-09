#include "vanadium/lint/Linter.h"

#include <algorithm>
#include <expected>
#include <vector>

#include <vanadium/ast/ASTNodes.h>
#include <vanadium/ast/ASTTypes.h>
#include <vanadium/core/Program.h>
#include <vanadium/lib/Arena.h>

#include "vanadium/lint/Context.h"
#include "vanadium/lint/Problem.h"

namespace {
bool IsRuleEnabled(std::string_view rule, std::span<std::string> patterns);
}  // namespace

namespace vanadium::lint {

void Linter::RegisterRule(const Rule& rule) {
  if (!IsRuleEnabled(rule.name, options_.checks)) {
    return;
  }

  rule.bind([&](ast::NodeKind kind) {
    matching_[kind].push_back(&rule);
  });
}

std::vector<Problem> Linter::Lint(const core::SourceFile& sf, lib::Arena& arena) const {
  if (!sf.module.has_value()) {
    return {};
  }

  Context ctx{sf, arena};

  const auto fire_rules = [&](const ast::Node* n) {
    if (auto it = matching_.find(n->nkind); it != matching_.end()) {
      for (const auto* rule : it->second) {
        RuleContext rule_ctx{ctx, *rule};
        rule->check(rule_ctx, n);
      }
    }
  };

  fire_rules(sf.ast.root);
  sf.ast.root->Accept([&](const ast::Node* n) {
    fire_rules(n);
    return true;
  });

  return std::move(ctx).Complete();
}

namespace {

[[nodiscard]] bool Conflicts(const ast::Range& lhs, const ast::Range& rhs) {
  const bool lhs_insertion = lhs.begin == lhs.end;
  const bool rhs_insertion = rhs.begin == rhs.end;

  if (lhs_insertion && rhs_insertion) {
    return lhs.begin == rhs.begin;
  }

  if (lhs_insertion) {
    return rhs.begin <= lhs.begin && lhs.begin <= rhs.end;
  }

  if (rhs_insertion) {
    return lhs.begin <= rhs.begin && rhs.begin <= lhs.end;
  }

  return lhs.begin < rhs.end && rhs.begin < lhs.end;
}

void SelectFixes(std::size_t current_src_len, const std::vector<Problem>& problems,
                 std::vector<const Autofix*>& result) {
  result.clear();

  for (const auto& problem : problems) {
    if (!problem.autofix) {
      continue;
    }

    const auto& autofix = *problem.autofix;

    if (autofix.range.end > current_src_len) {
      continue;
    }

    const bool conflicts = std::ranges::any_of(result, [&autofix](const auto* accepted) {
      return Conflicts(autofix.range, accepted->range);
    });
    if (conflicts) {
      continue;
    }

    result.push_back(&autofix);
  }
}

void ApplyFixes(std::string_view source, std::span<const Autofix* const> fixes, std::string& result) {
  std::vector<const Autofix*> ordered;
  ordered.assign(fixes.begin(), fixes.end());
  std::ranges::sort(ordered, [](const Autofix* lhs, const Autofix* rhs) {
    return lhs->range.begin < rhs->range.begin;
  });

  result.clear();
  result.reserve(source.size());

  std::size_t cursor = 0;
  for (const auto* autofix : ordered) {
    assert(autofix->range.begin >= cursor);
    assert(autofix->range.end <= source.size());

    result.append(source, cursor, autofix->range.begin - cursor);
    result.append(autofix->replacement);

    cursor = autofix->range.end;
  }
  result.append(source, cursor, source.size() - cursor);
}

}  // namespace

std::expected<FixResult, FixApplyingFailure> Linter::Fix(const core::SourceFile& file,
                                                         std::vector<Problem>&& original_problems,
                                                         lib::Arena& parent_arena) const {
  std::vector<const Autofix*> fixes;

  auto& arena = *parent_arena.Alloc<lib::Arena>();

  std::string fixed_source(file.ast.src);
  std::string scratch_buf;
  auto problems = std::move(original_problems);
  //
  constexpr std::size_t kMaxPasses = 10;
  std::size_t pass;
  for (pass = 0; pass < kMaxPasses; pass++) {
    SelectFixes(fixed_source.size(), problems, fixes);
    if (fixes.empty()) {
      break;
    }

    ApplyFixes(fixed_source, fixes, scratch_buf);
    std::swap(fixed_source, scratch_buf);

    const auto read_new_source_into_file = [&](std::string_view, std::string& srcbuf) -> void {
      srcbuf = fixed_source;
    };
    file.program->Commit([&](auto& modify) {
      modify.update(file.path, read_new_source_into_file);
    });
    arena.Reset();
    problems = Lint(file, arena);
  }

  if (pass == kMaxPasses) {
    return std::unexpected{FixApplyingFailure{.passes = pass}};
  }

  return FixResult{
      .new_source = fixed_source,
      .new_problems = std::move(problems),
  };
}

}  // namespace vanadium::lint

namespace {
// todo: extract & add unit tests
bool MatchWildcard(std::string_view pattern, std::string_view text) {
  std::size_t p = 0;
  std::size_t t = 0;
  std::size_t star_idx = std::string_view::npos;
  std::size_t match_idx = 0;

  while (t < text.size()) {
    if (p < pattern.size() && pattern[p] == text[t]) {
      ++p;
      ++t;
    } else if (p < pattern.size() && pattern[p] == '*') {
      star_idx = p;
      match_idx = t;
      ++p;
    } else if (star_idx != std::string_view::npos) {
      p = star_idx + 1;
      ++match_idx;
      t = match_idx;
    } else {
      return false;
    }
  }

  while (p < pattern.size() && pattern[p] == '*') {
    ++p;
  }

  return p == pattern.size();
}
bool IsRuleEnabled(std::string_view rule, std::span<std::string> patterns) {
  bool enabled = true;

  for (std::string_view pattern : patterns) {
    if (pattern.empty()) {
      continue;
    }

    bool negate = false;
    if (pattern.front() == '-') {
      negate = true;
      pattern.remove_prefix(1);
    }

    if (MatchWildcard(pattern, rule)) {
      enabled = !negate;
    }
  }

  return enabled;
}
}  // namespace
