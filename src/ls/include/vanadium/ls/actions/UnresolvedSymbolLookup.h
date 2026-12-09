#pragma once

#include <LSProtocol.h>

#include <vanadium/core/Program.h>
#include <vanadium/lib/FunctionRef.h>

namespace vanadium::ls::actions {

struct UnresolvedSymbolLookup {
  static void ResolveDiagnostic(std::vector<lsp::CodeAction>& result, const lsp::CodeActionParams&,
                                const lsp::Diagnostic&, const core::SourceFile&, lib::Arena&);
};

}  // namespace vanadium::ls::actions
