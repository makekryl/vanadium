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
#include "vanadium/lint/Rule.h"

namespace vanadium::lint {
namespace rules {

NoTransitiveImports::NoTransitiveImports() : Rule("no-transitive-imports") {}

void NoTransitiveImports::Exit(Context& ctx) {
  for (const auto& [import, desc] : ctx.GetFile().module->imports) {
    if (desc.transit) {
      std::string suggestion_buf;
      const auto* module = ctx.GetProgram().GetModule(import);
      if (!module) {
        continue;
      }
      // todo: deal with const_cast
      core::semantic::VisitImports<{.accept_private_imports = false}>(
          &const_cast<core::Program&>(ctx.GetProgram()), *module, [](const auto*, const auto&) {},
          [&](const auto* imported_module, [[maybe_unused]] const auto* via) {
            if (!ctx.GetFile().module->imports.contains(imported_module->name)) {
              std::format_to(std::back_inserter(suggestion_buf), "import from {} all;\n", imported_module->name);
            }
            return true;
          });
      if (!suggestion_buf.empty()) {
        suggestion_buf.pop_back();  // \n
        ctx.Report(this, desc.declaration->nrange, "replace transitive import with direct imports",
                   Autofix{
                       .range = desc.declaration->parent->nrange,
                       .replacement = std::move(suggestion_buf),
                   });
      }
    }
    if (desc.is_public) {
      const auto* vis = desc.declaration->parent->As<ast::nodes::Definition>()->visibility;
      ctx.Report(this, vis->range, "do not declare public imports",
                 Autofix{
                     .range = vis->range,
                     .replacement = "",
                 });
    }
  }
};

}  // namespace rules
}  // namespace vanadium::lint
