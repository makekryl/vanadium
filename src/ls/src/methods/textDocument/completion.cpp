#include "vanadium/ls/detail/Completion.h"

#include <LSProtocol.h>
#include <LSProtocolEx.h>

#include "vanadium/ls/LanguageServerContext.h"
#include "vanadium/ls/LanguageServerMethods.h"
#include "vanadium/ls/LsMethodImpl.h"

VLS_METHOD_REGISTRATOR(textDocument::completion)

namespace vanadium::ls {
rpc::ExpectedResult<lsp::CompletionResult> methods::textDocument::completion::invoke(
    LsContext& ctx, const lsp::CompletionParams& params) {
  return ctx.WithFile(params, detail::CollectCompletions)
      .transform([](auto v) -> lsp::CompletionResult {
        return v;
      })
      .value_or(nullptr);
}
}  // namespace vanadium::ls
