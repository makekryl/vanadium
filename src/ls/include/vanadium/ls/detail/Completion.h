#pragma once

#include <LSProtocol.h>

#include <vanadium/core/Program.h>
#include <vanadium/core/Semantic.h>
#include <vanadium/tooling/Solution.h>

namespace vanadium::ls {
namespace detail {

[[nodiscard]] lsp::CompletionList CollectCompletions(const lsp::CompletionParams&, const core::SourceFile&,
                                                     lib::Arena&);
[[nodiscard]] std::optional<lsp::CompletionItem> ResolveCompletionItem(const lsp::CompletionItem& original_completion,
                                                                       const tooling::Solution&, lib::Arena&);

}  // namespace detail
}  // namespace vanadium::ls
