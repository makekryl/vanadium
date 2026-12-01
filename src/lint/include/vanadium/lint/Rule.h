#pragma once

#include <string_view>

#include <vanadium/ast/ASTNodes.h>
#include <vanadium/lib/FunctionRef.h>

namespace vanadium::lint {

class RuleContext;

using MatcherRegistrar = lib::Consumer<ast::NodeKind>;

struct Rule {
  const std::string_view name;
  void (*bind)(MatcherRegistrar);
  void (*check)(RuleContext&, const ast::Node*);
};

}  // namespace vanadium::lint
