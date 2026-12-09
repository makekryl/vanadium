#include "vanadium/ls/detail/CodeAction.h"

#include <LSProtocol.h>
#include <LSProtocolEx.h>

#include "vanadium/core/Program.h"
#include "vanadium/ls/LanguageServerContext.h"
#include "vanadium/ls/LanguageServerMethods.h"
#include "vanadium/ls/LsMethodImpl.h"

VLS_METHOD_REGISTRATOR(textDocument::codeAction)

namespace vanadium::ls {
rpc::ExpectedResult<lsp::CodeActionResult> methods::textDocument::codeAction::invoke(
    LsContext& ctx, const lsp::CodeActionParams& params) {
  return ctx
      .WithFile(params,
                [&](const core::SourceFile& file) {
                  return detail::ProvideCodeActions(params, file, ctx.TemporaryArena());
                })
      .value_or(nullptr);
}
}  // namespace vanadium::ls
