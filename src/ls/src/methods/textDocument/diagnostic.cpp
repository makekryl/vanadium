#include "vanadium/ls/detail/Diagnostic.h"

#include <LSProtocol.h>

#include <vanadium/core/Program.h>

#include "vanadium/ls/LanguageServerContext.h"
#include "vanadium/ls/LanguageServerMethods.h"
#include "vanadium/ls/LanguageServerSession.h"
#include "vanadium/ls/LsMethodImpl.h"

VLS_METHOD_REGISTRATOR(textDocument::diagnostic)

namespace vanadium::ls {
rpc::ExpectedResult<lsp::DocumentDiagnosticReport> methods::textDocument::diagnostic::invoke(
    LsContext& ctx, const lsp::DocumentDiagnosticParams& params) {
  return ctx
      .WithFile(params,
                [&](const auto&, const core::SourceFile& file, LsSessionRef d) {
                  return lsp::RelatedFullDocumentDiagnosticReport{
                      .kind = "full",
                      .items = detail::CollectDiagnostics(file, d),
                  };
                })
      .value_or(lsp::RelatedFullDocumentDiagnosticReport{.kind = "full"});
}
}  // namespace vanadium::ls
