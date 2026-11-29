#include "vanadium/ls/LanguageServerContext.h"
#include "vanadium/ls/LanguageServerMethods.h"
#include "vanadium/ls/LsMethodImpl.h"

VLS_METHOD_REGISTRATOR(exit)

namespace vanadium::ls {
void methods::exit::invoke(LsContext&, const lib::jsonrpc::Empty&) {
  // TODO: exit gracefully
  std::exit(0);
}
}  // namespace vanadium::ls
