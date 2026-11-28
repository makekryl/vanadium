#include <LSProtocol.h>
#include <LSProtocolEx.h>

#include "vanadium/ls/LanguageServerConv.h"
#include "vanadium/ls/LanguageServerMethods.h"
#include "vanadium/ls/detail/SemanticTokens.h"

namespace vanadium::ls {
rpc::ExpectedResult<lsp::SemanticTokensRangeResult> methods::textDocument::semanticTokens::range::invoke(
    LsContext& ctx, const lsp::SemanticTokensRangeParams& params) {
  return ctx
      .WithFile(params,
                [&](const auto&, const core::SourceFile& file, LsSessionRef) {
                  return lsp::SemanticTokensRangeResult{
                      detail::CollectSemanticTokensInRange(file, conv::FromLSPRange(params.range, file.ast))};
                })
      .value_or(nullptr);
}
}  // namespace vanadium::ls
