#include <LSProtocol.h>

#include "vanadium/ls/LanguageServerContext.h"
#include "vanadium/ls/LanguageServerMethods.h"
#include "vanadium/ls/LsMethodImpl.h"

VLS_METHOD_REGISTRATOR(dollar::cancelRequest)

namespace vanadium::ls {
void methods::dollar::cancelRequest::invoke(LsContext&, const lsp::CancelParams&) {
  // TODO
}
}  // namespace vanadium::ls
