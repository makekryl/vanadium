#include <string_view>
#include <unordered_set>
#include <variant>
#include <vector>

#include <LSProtocolCodec.h>

#include <vanadium/core/Program.h>
#include <vanadium/lib/lserver/Connection.h>

#include "vanadium/lib/Arena.h"
#include "vanadium/ls/LanguageServerContext.h"
#include "vanadium/ls/LanguageServerConv.h"
#include "vanadium/ls/LanguageServerMethods.h"
#include "vanadium/ls/LanguageServerSession.h"
#include "vanadium/ls/LsMethodImpl.h"
#include "vanadium/ls/detail/Diagnostic.h"

VLS_METHOD_REGISTRATOR(textDocument::didChange)

namespace vanadium::ls {
void methods::textDocument::didChange::invoke(LsContext& ctx, const lsp::DidChangeTextDocumentParams& params) {
  ctx.WithFile(params, [&](const auto&, const core::SourceFile& file, LsSessionRef) {
    ctx.file_versions[file.path] = params.textDocument.version;

    const auto read_file = [&](std::string_view, std::string& srcbuf) -> void {
      if (params.contentChanges.size() == 1 &&
          std::holds_alternative<lsp::TextDocumentContentChangeWholeDocument>(params.contentChanges.front())) {
        const auto& revision = std::get<lsp::TextDocumentContentChangeWholeDocument>(params.contentChanges.front());
        srcbuf = std::move(revision.text);
        return;
      }

      for (const auto& v : params.contentChanges) {
        assert(std::holds_alternative<lsp::TextDocumentContentChangePartial>(v));

        const auto& change = std::get<lsp::TextDocumentContentChangePartial>(v);

        const auto range = conv::FromLSPRange(change.range, file.ast);
        srcbuf.replace(range.begin, range.Length(), change.text);
      }
    };

    std::vector<core::SourceFile*> affected_files;
    for (auto* opened_file : ctx.opened_files) {
      if (opened_file->module && file.module->dependents.contains(&(*opened_file->module))) {
        affected_files.emplace_back(opened_file);
      }
    }

    file.program->Commit([&](auto& modify) {
      modify.update(file.path, read_file);
    });

    lib::Arena diags_arena;
    ctx.connection->Notify<"textDocument/publishDiagnostics">(lsp::PublishDiagnosticsParams{
        .uri = params.textDocument.uri,
        .version = params.textDocument.version,
        .diagnostics = detail::CollectDiagnostics(file, ctx.linter.get(), diags_arena),
    });
    diags_arena.Reset();

    // TODO: refactor + support the new LSP pull diagnostics API
    for (auto* affected_file : affected_files) {
      ctx.connection->Notify<"textDocument/publishDiagnostics">(lsp::PublishDiagnosticsParams{
          .uri = ctx.PathToFileUri(affected_file->path),
          .diagnostics = detail::CollectDiagnostics(*affected_file, ctx.linter.get(), diags_arena),
      });
      diags_arena.Reset();
    }
  });
}
}  // namespace vanadium::ls
