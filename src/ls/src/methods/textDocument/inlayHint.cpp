#include "vanadium/ls/detail/InlayHint.h"

#include <LSProtocol.h>
#include <LSProtocolEx.h>

#include "vanadium/ls/LanguageServerContext.h"
#include "vanadium/ls/LanguageServerMethods.h"
#include "vanadium/ls/LsMethodImpl.h"

VLS_METHOD_REGISTRATOR(textDocument::inlayHint)

namespace vanadium::ls {

rpc::ExpectedResult<lsp::InlayHintResult> methods::textDocument::inlayHint::invoke(LsContext& ctx,
                                                                                   const lsp::InlayHintParams& params) {
  return ctx
      .WithFile(params,
                [&](const lsp::InlayHintParams&, const core::SourceFile& file, LsSessionRef) {
                  return detail::CollectInlayHints(params, file, ctx.TemporaryArena());
                })
      .transform([](auto v) -> lsp::InlayHintResult {
        return v;
      })
      .value_or(nullptr);
}
}  // namespace vanadium::ls
