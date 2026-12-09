#include <LSProtocol.h>
#include <LSProtocolEx.h>

#include <vanadium/ast/ASTNodes.h>
#include <vanadium/ast/ASTTypes.h>
#include <vanadium/core/Program.h>
#include <vanadium/core/Semantic.h>

#include "vanadium/ls/LanguageServerContext.h"
#include "vanadium/ls/LanguageServerConv.h"
#include "vanadium/ls/LanguageServerMethods.h"
#include "vanadium/ls/LsMethodImpl.h"
#include "vanadium/ls/detail/Definition.h"

VLS_METHOD_REGISTRATOR(textDocument::rename)

namespace vanadium::ls {

namespace {
lsp::RenameResult ProvideRename(const lsp::RenameParams& params, const core::SourceFile& file) {
  const auto symres = detail::FindSymbol(&file, params.position);
  if (!symres || !symres->scope || symres->node->nkind != ast::NodeKind::Ident) {
    return nullptr;
  }

  const auto* sym = symres->type.sym;
  const auto* scope = symres->scope;
  const auto sym_name = sym->GetName();

  if (!(sym->Flags() & (core::semantic::SymbolFlags::kVariable | core::semantic::SymbolFlags::kArgument))) {
    // TODO: support fields
    return nullptr;
  }

  lsp::WorkspaceEdit result;
  auto& changes = result.changes.emplace();
  auto& edits = changes[params.textDocument.uri];  // TODO: multifile support

  scope->Container()->Accept([&](const ast::Node* vn) {
    if (vn->nkind == ast::NodeKind::Ident && file.Text(vn) == sym_name) {
      edits.emplace_back(lsp::TextEdit{
          .range = conv::ToLSPRange(vn->nrange, file.ast),
          .newText = params.newName,
      });
    }
    return true;
  });

  return result;
}
}  // namespace

rpc::ExpectedResult<lsp::RenameResult> methods::textDocument::rename::invoke(LsContext& ctx,
                                                                             const lsp::RenameParams& params) {
  return ctx
      .WithFile(params,
                [&](const core::SourceFile& file) {
                  return ProvideRename(params, file);
                })
      .value_or(nullptr);
}
}  // namespace vanadium::ls
