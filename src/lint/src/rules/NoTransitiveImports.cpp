#include "vanadium/lint/rules/NoTransitiveImports.h"

#include <cstdio>
#include <format>
#include <iterator>
#include <ranges>
#include <string_view>

#include <vanadium/ast/ASTNodes.h>
#include <vanadium/core/Program.h>
#include <vanadium/core/utils/ImportVisitor.h>

#include "vanadium/lint/Context.h"
#include "vanadium/lint/Problem.h"
#include "vanadium/lint/Rule.h"

namespace vanadium::lint::rules {

namespace {
void Check(RuleContext& ctx, const ast::Node*) {
  for (const auto& [import, desc] : ctx.File().module->imports) {
    if (desc.transit) {
      std::string suggestion_buf;
      const auto* module = ctx.Program().GetModule(import);
      if (!module) {
        continue;
      }
      // todo: deal with const_cast
      core::semantic::VisitImports<{.accept_private_imports = false}>(
          &const_cast<core::Program&>(ctx.Program()), *module, [](const auto*, const auto&) {},
          [&](const auto* imported_module, [[maybe_unused]] const auto* via) {
            if (!ctx.File().module->imports.contains(imported_module->name)) {
              std::format_to(std::back_inserter(suggestion_buf), "import from {} all;\n", imported_module->name);
            }
            return true;
          });
      if (!suggestion_buf.empty()) {
        suggestion_buf.pop_back();  // \n
        ctx.Report(desc.declaration->nrange, "prefer direct imports over transitive ones", ProblemFlags::kNone,
                   Autofix{
                       .range = desc.declaration->parent->nrange,
                       .replacement = ctx.Arena().Take(std::move(suggestion_buf)),
                       .action_label = "Replace transitive import with direct imports",
                   });
      }
    }
    if (desc.is_public) {
      const auto* vis = desc.declaration->parent->As<ast::nodes::Definition>()->visibility;
      ctx.Report(vis->range, "do not declare public imports");
    }
  }
}
}  // namespace

constexpr Rule NoTransitiveImports{
    .name = "no-transitive-imports",
    .bind =
        [](MatcherRegistrar match) {
          match(ast::NodeKind::RootNode);
        },
    .check = &Check,
};

}  // namespace vanadium::lint::rules
