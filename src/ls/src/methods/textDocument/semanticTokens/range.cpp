#include <LSProtocol.h>
#include <LSProtocolEx.h>

#include "vanadium/ls/LanguageServerContext.h"
#include "vanadium/ls/LanguageServerConv.h"
#include "vanadium/ls/LanguageServerMethods.h"
#include "vanadium/ls/LsMethodImpl.h"
#include "vanadium/ls/detail/SemanticTokens.h"

VLS_METHOD_REGISTRATOR(textDocument::semanticTokens::range)

namespace vanadium::ls {
rpc::ExpectedResult<lsp::SemanticTokensRangeResult> methods::textDocument::semanticTokens::range::invoke(
    LsContext& ctx, const lsp::SemanticTokensRangeParams& params) {
  return ctx
      .WithFile(params,
                [&](const auto&, const core::SourceFile& file, LsSessionRef) -> lsp::SemanticTokensRangeResult {
                  auto& tokens = ctx.TemporaryArena().Take(
                      detail::CollectSemanticTokens(file, conv::FromLSPRange(params.range, file.ast)));
                  return lsp::SemanticTokens{.data = tokens};
                })
      .value_or(nullptr);
}
}  // namespace vanadium::ls
