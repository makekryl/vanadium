#pragma once

#include <expected>
#include <string>
#include <unordered_map>
#include <vector>

#include <vanadium/ast/ASTNodes.h>
#include <vanadium/lib/Arena.h>
#include <vanadium/lib/FunctionRef.h>

#include "vanadium/lint/Problem.h"
#include "vanadium/lint/Rule.h"

namespace vanadium::lint {

struct FixResult {
  std::string new_source;
  std::vector<Problem> new_problems;
};

struct FixApplyingFailure {
  std::size_t passes;
};

struct LinterOptions {
  std::vector<std::string> checks;
};

class Linter {
 public:
  Linter(LinterOptions options) : options_{std::move(options)} {}

  void RegisterRule(const Rule&);

  std::vector<Problem> Lint(const core::SourceFile&, lib::Arena&) const;

  std::expected<FixResult, FixApplyingFailure> Fix(const core::SourceFile&, std::vector<Problem>&& problems,
                                                   lib::Arena&) const;

 private:
  void BindRule(Rule&);

  std::unordered_map<ast::NodeKind, std::vector<const Rule*>> matching_;
  std::vector<const Rule*> rules_;
  LinterOptions options_;
};

}  // namespace vanadium::lint
