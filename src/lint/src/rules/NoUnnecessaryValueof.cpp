#include "vanadium/lint/rules/NoUnnecessaryValueof.h"

#include <vanadium/ast/ASTNodes.h>
#include <vanadium/ast/utils/ASTUtils.h>
#include <vanadium/core/Semantic.h>
#include <vanadium/core/TypeChecker.h>
#include <vanadium/core/utils/SemanticUtils.h>

#include "vanadium/lint/Context.h"
#include "vanadium/lint/Rule.h"

namespace vanadium::lint::rules {

namespace {
void Check(RuleContext& ctx, const ast::Node* n) {
  const auto* m = n->As<ast::nodes::CallExpr>();
  if (m->fun->nkind != ast::NodeKind::Ident || m->args->list.size() != 1) {
    return;
  }

  const auto callee = ctx.File().Text(m->fun);
  if (callee != "valueof" && callee != "isvalue") {
    return;
  }

  const auto* scope = core::semantic::utils::FindScope(ctx.File().module->scope, m);
  auto argtype = core::checker::ResolveExprSymbol(&ctx.File(), scope, m->args->list[0]);

  if (!argtype || (argtype->Flags() & core::semantic::SymbolFlags::kTemplate)) {
    return;
  }

  if (argtype->Flags() & core::semantic::SymbolFlags::kFunction) {
    argtype = core::checker::ResolveCallableReturnType(ast::utils::SourceFileOf(argtype->Declaration()),
                                                       argtype->Declaration()->As<ast::nodes::Decl>());
    if (!argtype) {
      return;
    }
  }

  if (argtype.restriction == core::checker::TemplateRestrictionKind::kNone) [[unlikely]] {
    ctx.Report(m->fun->nrange, std::format("{}'s argument is already a value", callee), ProblemFlags::kUnnecessary);
  }
}
}  // namespace

constexpr Rule NoUnnecessaryValueof{
    .name = "no-unnecessary-valueof",
    .bind =
        [](MatcherRegistrar match) {
          match(ast::NodeKind::CallExpr);
        },
    .check = &Check,
};

}  // namespace vanadium::lint::rules
