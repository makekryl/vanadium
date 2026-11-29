#include "vanadium/ls/aux/SemanticTokensLegend.h"

#include <magic_enum/magic_enum.hpp>

#include <LSProtocol.h>

// NOLINTBEGIN(readability-identifier-naming)
template <>
struct magic_enum::customize::enum_range<lsp::SemanticTokenModifiers> {
  static constexpr bool is_flags = true;
};
// NOLINTEND(readability-identifier-naming)

namespace {
template <typename E>
std::vector<std::string> RuntimeConvertEnumNames() {
  constexpr auto kValues = magic_enum::enum_values<E>();

  std::vector<std::string> result;
  result.reserve(kValues.size());

  for (const auto value : kValues) {
    auto name = magic_enum::enum_name(value);

    std::string modifier{name.substr(1)};
    if (!modifier.empty()) {
      modifier[0] = static_cast<char>(std::tolower(static_cast<unsigned char>(modifier[0])));
    }

    result.push_back(std::move(modifier));
  }

  return result;
}
}  // namespace

namespace vanadium::ls::aux {
std::vector<std::string> BuiltinSemanticTokenTypes() {
  return RuntimeConvertEnumNames<lsp::SemanticTokenTypes>();
}
std::vector<std::string> BuiltinSemanticTokenModifiers() {
  return RuntimeConvertEnumNames<lsp::SemanticTokenModifiers>();
}
}  // namespace vanadium::ls::aux
