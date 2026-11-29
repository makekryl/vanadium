#include <LSProtocol.h>

#include "vanadium/ls/LanguageServerContext.h"
#include "vanadium/ls/LanguageServerMethods.h"
#include "vanadium/ls/LsMethodImpl.h"

VLS_METHOD_REGISTRATOR(dollar::setTrace)

namespace vanadium::ls {
void methods::dollar::setTrace::invoke(LsContext&, const lsp::SetTraceParams&) {
  // TODO
}
}  // namespace vanadium::ls
