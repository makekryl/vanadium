#include "vanadium/ls/detail/Definition.h"

#include <LSProtocol.h>

#include <vanadium/ast/ASTNodes.h>
#include <vanadium/ast/ASTTypes.h>
#include <vanadium/ast/utils/ASTUtils.h>
#include <vanadium/core/Program.h>
#include <vanadium/core/Semantic.h>
#include <vanadium/lib/Arena.h>
#include <vanadium/tooling/Solution.h>

#include "vanadium/ls/LanguageServerContext.h"
#include "vanadium/ls/LanguageServerConv.h"
#include "vanadium/ls/LanguageServerLogger.h"
#include "vanadium/ls/LanguageServerMethods.h"
#include "vanadium/ls/LsMethodImpl.h"

VLS_METHOD_REGISTRATOR(textDocument::definition)

namespace vanadium::ls {

namespace {
lsp::DefinitionResult ProvideDefinition(const lsp::DefinitionParams& params, const core::SourceFile& file,
                                        const tooling::Solution& solution, lib::Arena& arena) {
  const auto symres = detail::FindSymbol(&file, params.position);
  if (!symres) {
    return nullptr;
  }
  const auto* sym = symres->type.sym;

  if (!sym || (sym->Flags() & (core::semantic::SymbolFlags::kBuiltin | core::semantic::SymbolFlags::kBuiltin))) {
    return nullptr;
  }
  if (sym->Flags() & core::semantic::SymbolFlags::kImportedModule) {
    const auto* module = file.program->GetModule(sym->GetName());
    if (!module) {
      return nullptr;
    }
    return lsp::Location{
        .uri = arena.Take(PathToFileUri(solution, module->sf->path)),
        .range = {},
    };
  }

  const auto* decl = sym->Declaration();
  const auto* provider_file = ast::utils::SourceFileOf(decl);

  VLS_DEBUG("provenance DECL = {}", (int)decl->nkind);
  if (const auto& provenance = provider_file->ast.GetProvenance(decl); provenance) {
    const auto& terminal_ep = provenance->front();
    return lsp::Location{
        .uri = arena.Take(PathToFileUri(solution, terminal_ep.SourceFile()->path)),
        .range = conv::ToLSPRange(terminal_ep.range, terminal_ep.SourceFile()->ast),
    };
  }

  const auto& uri = arena.Take(PathToFileUri(solution, provider_file->path));
  return lsp::Location{
      .uri = uri,
      .range = conv::ToLSPRange(detail::GetReadableDefinition(decl)->nrange, provider_file->ast),
  };
}
}  // namespace

rpc::ExpectedResult<lsp::DefinitionResult> methods::textDocument::definition::invoke(
    LsContext& ctx, const lsp::DefinitionParams& params) {
  return ctx
      .WithFile(params,
                [&](const core::SourceFile& file) {
                  return ProvideDefinition(params, file, *ctx.solution, ctx.TemporaryArena());
                })
      .value_or(nullptr);
}
}  // namespace vanadium::ls
