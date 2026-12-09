#include <LSProtocol.h>

#include "vanadium/ls/LanguageServerContext.h"
#include "vanadium/ls/LanguageServerMethods.h"
#include "vanadium/ls/LsMethodImpl.h"
#include "vanadium/ls/detail/InlayHint.h"

VLS_METHOD_REGISTRATOR(inlayHint::resolve)

namespace vanadium::ls {
rpc::ExpectedResult<lsp::InlayHint> methods::inlayHint::resolve::invoke(LsContext& ctx, const lsp::InlayHint& hint) {
  return ctx.LockData([&] {
    return detail::ResolveInlayHint(hint, *ctx.solution, ctx.TemporaryArena()).value_or(hint);
  });
}
}  // namespace vanadium::ls
