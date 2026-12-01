#include <LSProtocol.h>

#include <vanadium/core/Program.h>

#include "vanadium/ls/LanguageServerContext.h"
#include "vanadium/ls/LanguageServerMethods.h"
#include "vanadium/ls/LanguageServerSession.h"
#include "vanadium/ls/LsMethodImpl.h"
#include "vanadium/ls/aux/SemanticTokensCache.h"

VLS_METHOD_REGISTRATOR(textDocument::didClose)

namespace vanadium::ls {
void methods::textDocument::didClose::invoke(LsContext& ctx, const lsp::DidCloseTextDocumentParams& params) {
  ctx.WithFile(params, [&](const lsp::DidCloseTextDocumentParams&, const core::SourceFile& file, LsSessionRef) {
    const_cast<core::SourceFile&>(file).skip_analysis = true;
    ctx.opened_files.erase(const_cast<core::SourceFile*>(&file));
    ctx.semantic_tokens->Evict(file);
  });
}
}  // namespace vanadium::ls
