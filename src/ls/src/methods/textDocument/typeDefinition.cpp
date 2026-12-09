#include <optional>

#include <LSProtocol.h>

#include <vanadium/ast/ASTNodes.h>
#include <vanadium/ast/ASTTypes.h>
#include <vanadium/ast/utils/ASTUtils.h>
#include <vanadium/core/Program.h>
#include <vanadium/core/Semantic.h>
#include <vanadium/core/TypeChecker.h>
#include <vanadium/core/utils/SemanticUtils.h>
#include <vanadium/lib/Arena.h>
#include <vanadium/tooling/Solution.h>

#include "vanadium/ls/LanguageServerContext.h"
#include "vanadium/ls/LanguageServerConv.h"
#include "vanadium/ls/LanguageServerMethods.h"
#include "vanadium/ls/LsMethodImpl.h"
#include "vanadium/ls/detail/Definition.h"

VLS_METHOD_REGISTRATOR(textDocument::typeDefinition)

namespace vanadium::ls {

namespace {
lsp::TypeDefinitionResult ProvideTypeDefinition(const lsp::TypeDefinitionParams& params, const core::SourceFile& file,
                                                const tooling::Solution& solution, lib::Arena& arena) {
  const auto symres = detail::FindSymbol(&file, params.position);
  if (!symres) {
    return nullptr;
  }
  const auto* sym = symres->type.sym;

  if (!sym || (sym->Flags() & core::semantic::SymbolFlags::kBuiltin)) {
    return nullptr;
  }
  const auto* decl = sym->Declaration()->As<ast::nodes::Decl>();
  const auto* provider_file = ast::utils::SourceFileOf(decl);

  const auto* type_sym = core::checker::ResolveDeclarationType(provider_file, decl).sym;
  if (!type_sym) {
    return nullptr;
  }

  const auto* type_decl = detail::GetReadableDefinition(type_sym->Declaration());
  const auto* type_file = ast::utils::SourceFileOf(type_decl);

  return lsp::Location{
      .uri = arena.Take(PathToFileUri(solution, type_file->path)),
      .range = conv::ToLSPRange(type_decl->nrange, type_file->ast),
  };
}
}  // namespace

rpc::ExpectedResult<lsp::TypeDefinitionResult> methods::textDocument::typeDefinition::invoke(
    LsContext& ctx, const lsp::TypeDefinitionParams& params) {
  return ctx
      .WithFile(params,
                [&](const core::SourceFile& file) {
                  return ProvideTypeDefinition(params, file, *ctx.solution, ctx.TemporaryArena());
                })
      .value_or(nullptr);
}
}  // namespace vanadium::ls
