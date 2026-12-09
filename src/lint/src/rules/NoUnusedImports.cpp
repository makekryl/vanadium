#include "vanadium/lint/rules/NoUnusedImports.h"

#include <cstdio>
#include <cstdlib>
#include <format>
#include <ranges>
#include <string_view>
#include <unordered_set>
#include <utility>

#include <vanadium/ast/ASTNodes.h>
#include <vanadium/core/Program.h>
#include <vanadium/lib/ArenaString.h>

#include "vanadium/lint/Context.h"
#include "vanadium/lint/Problem.h"
#include "vanadium/lint/Rule.h"

namespace vanadium::lint::rules {

namespace {
const core::ImportDescriptor& FindImport(const core::ModuleDescriptor& module, std::string_view import, bool transit) {
  const auto range = module.ImportsOf(import);
  const auto& it = std::ranges::find_if(range, [&transit](const core::ImportDescriptor& idesc) {
    return idesc.transit == transit;
  });
  if (it != range.end()) {
    return *it;
  }

  std::unreachable();
}

void Check(RuleContext& ctx, const ast::Node*) {
  const auto report_import = [&](const ast::nodes::ImportDecl* decl, std::string_view message) {
    ctx.Report(decl->nrange, message, ProblemFlags::kUnnecessary,
               Autofix::Removal(ctx.File(), decl->parent->nrange, "Remove unused import"));
  };

  std::unordered_set<std::string_view> unused_imports;
  std::unordered_set<std::string_view> unused_transit_imports;
  for (const auto& [import, desc] : ctx.File().module->imports) {
    if (desc.is_public || desc.used_directly) {
      continue;
    }
    if (desc.transit) {
      unused_transit_imports.insert(import);
      continue;
    }
    unused_imports.insert(import);
  }

  for (const auto& dependency : ctx.File().module->dependencies | std::ranges::views::keys) {
    unused_imports.erase(dependency->name);
  }
  for (const auto& import : unused_imports) {
    const auto* module = ctx.Program().GetModule(import);
    if (module == nullptr || !module->sf->ast.errors.empty()) {
      continue;
    }
    const auto* decl = FindImport(*ctx.File().module, import, false).declaration;
    report_import(decl, "imported module is not used directly");
  }

  for (const auto& used_transit : ctx.File().module->transitive_dependency_providers) {
    unused_transit_imports.erase(used_transit->name);
  }
  for (const auto& import : unused_transit_imports) {
    const auto* module = ctx.Program().GetModule(import);
    if (module == nullptr || !module->sf->ast.errors.empty()) {
      continue;
    }
    const auto* decl = FindImport(*ctx.File().module, import, true).declaration;
    report_import(decl,
                  lib::FormatStringToArena(ctx.Arena(), "public imports of imported module '{}' are not used", import));
  }
}
}  // namespace

constexpr Rule NoUnusedImports{
    .name = "no-unused-imports",
    .bind =
        [](MatcherRegistrar match) {
          match(ast::NodeKind::RootNode);
        },
    .check = &Check,
};

}  // namespace vanadium::lint::rules
