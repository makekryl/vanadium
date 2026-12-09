#include "vanadium/ls/detail/Completion.h"

#include <LSProtocol.h>
#include <LSProtocolEx.h>

#include <vanadium/core/Program.h>

#include "vanadium/ls/LanguageServerContext.h"
#include "vanadium/ls/LanguageServerMethods.h"
#include "vanadium/ls/LsMethodImpl.h"

VLS_METHOD_REGISTRATOR(textDocument::completion)

namespace vanadium::ls {
rpc::ExpectedResult<lsp::CompletionResult> methods::textDocument::completion::invoke(
    LsContext& ctx, const lsp::CompletionParams& params) {
  return ctx
      .WithFile(params,
                [&](const core::SourceFile& file) -> lsp::CompletionResult {
                  return detail::CollectCompletions(params, file, ctx.TemporaryArena());
                })
      .value_or(nullptr);
}
}  // namespace vanadium::ls
