#pragma once

#include <vanadium/core/Program.h>

namespace vanadium::ls::detail {

using SemanticTokensVec = std::vector<std::uint32_t>;
using SemanticTokensSpan = std::span<SemanticTokensVec::value_type>;

SemanticTokensVec CollectSemanticTokens(const core::SourceFile& file);
SemanticTokensVec CollectSemanticTokens(const core::SourceFile& file, const ast::Range& requested_range);

}  // namespace vanadium::ls::detail
