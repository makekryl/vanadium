#include <csignal>

#include <LSProtocol.h>

#include "vanadium/ls/LanguageServerContext.h"
#include "vanadium/ls/LanguageServerMethods.h"
#include "vanadium/ls/LsMethodImpl.h"

VLS_METHOD_REGISTRATOR(textDocument::didSave)

namespace vanadium::ls {
void methods::textDocument::didSave::invoke(LsContext&, const lsp::DidSaveTextDocumentParams&) {}
}  // namespace vanadium::ls
