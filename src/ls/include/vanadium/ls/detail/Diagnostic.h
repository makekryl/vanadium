#pragma once

#include <vector>

#include <LSProtocol.h>

#include <vanadium/core/Program.h>
#include <vanadium/lib/Arena.h>
#include <vanadium/lint/Linter.h>

namespace vanadium::ls {
namespace detail {

std::vector<lsp::Diagnostic> CollectDiagnostics(const core::SourceFile& file, const lint::Linter*, lib::Arena&);

}  // namespace detail
}  // namespace vanadium::ls
