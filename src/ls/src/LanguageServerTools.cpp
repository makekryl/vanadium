#include "vanadium/ls/LanguageServerTools.h"

#include <memory>

#include <vanadium/format/AstPrinter.h>
#include <vanadium/lint/Linter.h>
#include <vanadium/lint/rules/NoEmpty.h>
#include <vanadium/lint/rules/NoTransitiveImports.h>
#include <vanadium/lint/rules/NoUnnecessaryValueof.h>
#include <vanadium/lint/rules/NoUnusedImports.h>
#include <vanadium/lint/rules/NoUnusedVars.h>
#include <vanadium/tooling/Solution.h>

#include "vanadium/ls/LanguageServerContext.h"
#include "vanadium/ls/LanguageServerLogger.h"
#include "vanadium/ls/LanguageServerToolsOptions.h"

namespace vanadium::ls {

void SetupTools(LsContext& ctx) {
  if (!ctx.solution) {
    return;
  }

  auto pmanifest = ls::tools::ReadPartialManifest(ctx.solution->RootProject());
  if (!pmanifest) {
    VLS_ERROR("Failed to read tools options: {}", pmanifest.error().String());
    return;
  }

  auto& tc = pmanifest->tools;
  {
    auto opts = tc->fmt.value_or(format::PrintOptions{});
    VLS_INFO("Formatter options: tab_width={}, print_width={}, max_empty_newlines={}, sort_imports={}",  //
             opts.tab_width, opts.print_width, opts.max_empty_newlines, opts.sort_imports);
    ctx.fmt_opts = std::make_unique<format::PrintOptions>(std::move(opts));
  }

  {
    auto opts = tc->lint.value_or(lint::LinterOptions{});
    VLS_INFO("Linter options: checks='{}'",
             std::ranges::to<std::string>(opts.checks | std::views::join_with(std::string_view(", "))));
    ctx.linter = std::make_unique<lint::Linter>(std::move(opts));
  }
  for (const auto* rule : {
           &lint::rules::NoEmpty,
           &lint::rules::NoUnusedVars,
           &lint::rules::NoUnusedImports,
           &lint::rules::NoUnnecessaryValueof,
           &lint::rules::NoTransitiveImports,
       }) {
    ctx.linter->RegisterRule(*rule);
  }
}

}  // namespace vanadium::ls
