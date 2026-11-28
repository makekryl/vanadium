#pragma once

#include <LSProtocol.h>

#include <vanadium/core/Program.h>

namespace vanadium::ls::detail {

lsp::SemanticTokens CollectSemanticTokensInRange(const core::SourceFile& file, const ast::Range& requested_range);

}
