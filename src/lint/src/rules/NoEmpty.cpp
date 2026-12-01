#include "vanadium/lint/rules/NoEmpty.h"

#include <vanadium/ast/ASTNodes.h>

#include "vanadium/lint/Context.h"
#include "vanadium/lint/Rule.h"

namespace vanadium::lint::rules {

constexpr Rule NoEmpty{
    .name = "no-empty",
    .bind =
        [](MatcherRegistrar match) {
          match(ast::NodeKind::BlockStmt);
        },
    .check =
        [](RuleContext& ctx, const ast::Node* n) {
          if (n->parent->nkind != ast::NodeKind::BlockStmt) {
            return;
          }

          const auto* b = n->As<ast::nodes::BlockStmt>();
          if (b->stmts.empty()) {
            ctx.Report(b->nrange, "empty block");
          }
        },
};

}  // namespace vanadium::lint::rules
