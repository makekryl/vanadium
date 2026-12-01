#pragma once

#include <string>
#include <vector>

#include <vanadium/ast/ASTTypes.h>
#include <vanadium/core/Program.h>

#include "vanadium/lib/Arena.h"
#include "vanadium/lint/Problem.h"
#include "vanadium/lint/Rule.h"

namespace vanadium::lint {

class Context {
 public:
  Context(const core::SourceFile& sf, lib::Arena& arena) : sf_(&sf), arena_{arena} {}

  void Report(const Rule& reporter, const ast::Range& range, std::string&& description,
              ProblemFlags flags = ProblemFlags::kNone, std::optional<Autofix> autofix = std::nullopt) {
    const auto* p_autofix = autofix ? &arena_.Take(std::move(*autofix)) : nullptr;
    problems_.emplace_back(range, std::move(description), &reporter, p_autofix, flags);
  }

  [[nodiscard]] const core::SourceFile& GetFile() const {
    return *sf_;
  }

  [[nodiscard]] lib::Arena& Arena() const {
    return arena_;
  }

  std::vector<Problem>&& Complete() && {
    return std::move(problems_);
  }

 private:
  std::vector<Problem> problems_;
  const core::SourceFile* sf_;
  lib::Arena& arena_;
};

class RuleContext {
 public:
  RuleContext(Context& ctx, const Rule& rule) : ctx_{ctx}, rule_{rule} {}

  void Report(const ast::Range& range, std::string&& description, ProblemFlags flags = ProblemFlags::kNone,
              std::optional<Autofix> autofix = std::nullopt) {
    ctx_.Report(rule_, range, std::move(description), flags, std::move(autofix));
  }

  [[nodiscard]] const core::SourceFile& File() const noexcept {
    return ctx_.GetFile();
  }

  [[nodiscard]] const core::Program& Program() const noexcept {
    return *File().program;
  }

  [[nodiscard]] lib::Arena& Arena() const {
    return ctx_.Arena();
  }

 private:
  Context& ctx_;
  const Rule& rule_;
};

}  // namespace vanadium::lint
