#include "vanadium/lint/Problem.h"

#include <string_view>

#include <vanadium/core/Program.h>

namespace vanadium::lint {

Autofix Autofix::Removal(const core::SourceFile& file, const ast::Range& range, std::string_view action_label) {
  return {
      .range =
          {
              .begin = range.begin,
              .end = range.end + (file.ast.src[range.end] == '\n' ? 1 : 0),
          },
      .replacement = "",
      .action_label = action_label,
  };
}

}  // namespace vanadium::lint
