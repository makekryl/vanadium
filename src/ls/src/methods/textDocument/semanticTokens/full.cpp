#include <LSProtocol.h>
#include <LSProtocolEx.h>

#include "vanadium/ls/LanguageServerContext.h"
#include "vanadium/ls/LanguageServerMethods.h"
#include "vanadium/ls/LsMethodImpl.h"
#include "vanadium/ls/aux/SemanticTokensCache.h"
#include "vanadium/ls/detail/SemanticTokens.h"

VLS_METHOD_REGISTRATOR(textDocument::semanticTokens::full)

namespace vanadium::ls {
rpc::ExpectedResult<lsp::SemanticTokensResult> methods::textDocument::semanticTokens::full::invoke(
    LsContext& ctx, const lsp::SemanticTokensParams& params) {
  return ctx
      .WithFile(params,
                [&](const auto&, const core::SourceFile& file, LsSessionRef) {
                  auto tokens = detail::CollectSemanticTokens(file);
                  return lsp::SemanticTokensResult{ctx.semantic_tokens->StoreFull(file, std::move(tokens))};
                })
      .value_or(nullptr);
}
}  // namespace vanadium::ls
