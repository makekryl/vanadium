#pragma once

#include <LSProtocol.h>

#include <vanadium/core/Program.h>
#include <vanadium/lib/Arena.h>

namespace vanadium::tooling {
class Solution;
}

namespace vanadium::ls {
namespace detail {

[[nodiscard]] std::vector<lsp::InlayHint> CollectInlayHints(const lsp::InlayHintParams&, const core::SourceFile&,
                                                            lib::Arena&);

[[nodiscard]] std::optional<lsp::InlayHint> ResolveInlayHint(const lsp::InlayHint&, const tooling::Solution&,
                                                             lib::Arena&);

}  // namespace detail
}  // namespace vanadium::ls
