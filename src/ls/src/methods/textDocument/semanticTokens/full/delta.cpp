#include <LSProtocol.h>
#include <LSProtocolEx.h>

#include "vanadium/ls/LanguageServerContext.h"
#include "vanadium/ls/LanguageServerMethods.h"
#include "vanadium/ls/LsMethodImpl.h"
#include "vanadium/ls/aux/SemanticTokensCache.h"
#include "vanadium/ls/detail/SemanticTokens.h"

VLS_METHOD_REGISTRATOR(textDocument::semanticTokens::delta)

namespace vanadium::ls {
rpc::ExpectedResult<lsp::SemanticTokensDeltaResult> methods::textDocument::semanticTokens::delta::invoke(
    LsContext& ctx, const lsp::SemanticTokensDeltaParams& params) {
  return ctx
      .WithFile(params,
                [&](const auto&, const core::SourceFile& file, LsSessionRef) -> lsp::SemanticTokensDeltaResult {
                  auto new_tokens = detail::CollectSemanticTokens(file);
                  auto result = ctx.semantic_tokens->ComputeDelta(file, params.previousResultId, std::move(new_tokens));
                  if (result) {
                    return std::move(*result);
                  }
                  return std::move(result.error());
                })
      .value_or(nullptr);
}
}  // namespace vanadium::ls
