#pragma once

#include <string_view>

#include <vanadium/ast/ASTTypes.h>
#include <vanadium/lib/EnumFlags.h>

#include "vanadium/lint/Rule.h"

namespace vanadium::core {
struct SourceFile;
}

namespace vanadium::lint {

struct Autofix {
  ast::Range range;
  std::string_view replacement;
  std::string_view action_label;

  static Autofix Removal(const core::SourceFile&, const ast::Range&, std::string_view action_label = {});
};

enum class ProblemFlags : std::uint8_t {
  kNone = 0,
  kUnnecessary = 1 << 0,
  kDeprecated = 1 << 1,
};
ENUM_FLAGS_TRAITS(ProblemFlags);

struct Problem {
  ast::Range range;
  std::string_view description;
  const Rule* reporter;
  const Autofix* autofix{nullptr};  // optional
  ProblemFlags flags;
};

}  // namespace vanadium::lint
