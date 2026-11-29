#include "vanadium/ls/LanguageServerContext.h"
#include "vanadium/ls/LanguageServerMethods.h"
#include "vanadium/ls/LsMethodImpl.h"

VLS_METHOD_REGISTRATOR(shutdown)

namespace vanadium::ls {
rpc::ExpectedResult<std::nullptr_t> methods::shutdown::invoke(LsContext&, const lib::jsonrpc::Empty&) {
  return std::nullptr_t{};
}
}  // namespace vanadium::ls
