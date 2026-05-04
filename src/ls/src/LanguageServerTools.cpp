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
  // TODO: support linter configuration
  ctx.linter->RegisterRule<lint::rules::NoEmpty>();
  ctx.linter->RegisterRule<lint::rules::NoUnusedVars>();
  ctx.linter->RegisterRule<lint::rules::NoUnusedImports>();
  ctx.linter->RegisterRule<lint::rules::NoUnnecessaryValueof>();
  ctx.linter->RegisterRule<lint::rules::NoTransitiveImports>();

  if (!ctx.solution) {
    return;
  }

  const auto& pmanifest = ls::tools::ReadPartialManifest(ctx.solution->RootProject());
  if (!pmanifest) {
    VLS_ERROR("Failed to read tools options: {}", pmanifest.error().String());
    return;
  }

  const auto& tc = pmanifest->tools;
  if (const auto& c = tc->fmt) {
    ctx.fmt_opts = std::make_unique<format::PrintOptions>(*c);
    VLS_INFO("Formatter options: tab_width={}, print_width={}, max_empty_newlines={}, sort_imports={}",  //
             ctx.fmt_opts->tab_width, ctx.fmt_opts->print_width, ctx.fmt_opts->max_empty_newlines,
             ctx.fmt_opts->sort_imports);
  }
}

}  // namespace vanadium::ls
