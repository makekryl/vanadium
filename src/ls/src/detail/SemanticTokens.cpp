#include "vanadium/ls/detail/SemanticTokens.h"

#include <LSProtocol.h>

#include <vanadium/ast/ASTNodes.h>
#include <vanadium/ast/ASTTypes.h>
#include <vanadium/core/Program.h>
#include <vanadium/core/Semantic.h>
#include <vanadium/core/TypeChecker.h>
#include <vanadium/core/utils/ScopedNodeVisitor.h>
#include <vanadium/lib/EnumFlags.h>

#include "vanadium/ls/LanguageServerConv.h"

namespace lsp {
ENUM_FLAGS_TRAITS(SemanticTokenModifiers);
}  // namespace lsp

namespace vanadium::ls::detail {
namespace {
struct SemanticToken {
  lsp::SemanticTokenTypes type;
  lsp::SemanticTokenModifiers modifiers;

  SemanticToken(lsp::SemanticTokenTypes type_,
                lsp::SemanticTokenModifiers modifiers_ = lsp::SemanticTokenModifiers::kUnset)
      : type{type_}, modifiers{modifiers_} {}
};

std::optional<SemanticToken> HighlightIdent(const core::SourceFile* file, const core::semantic::Scope* scope,
                                            const ast::nodes::Ident* ident) {
  switch (ident->parent->nkind) {
    case ast::NodeKind::AssignmentExpr: {
      const auto* ae = ident->parent->As<ast::nodes::AssignmentExpr>();
      if (ident == ae->property && ae->parent->nkind == ast::NodeKind::CompositeLiteral) {
        return SemanticToken{lsp::SemanticTokenTypes::kProperty};
      }
      break;
    }

    case ast::NodeKind::CallExpr:
      if (ident->parent->nkind != ast::NodeKind::EnumTypeDecl) {
        break;
      }
      [[fallthrough]];
    case ast::NodeKind::EnumTypeDecl:
      return SemanticToken{lsp::SemanticTokenTypes::kEnummember};

    default:
      break;
  }

  const auto sym = core::checker::ResolveExprSymbol(file, scope, ident);
  if (!sym) {
    return std::nullopt;
  }

  if (sym->Flags() & core::semantic::SymbolFlags::kTemplate) {
    if (ident->parent->nkind == ast::NodeKind::TemplateDecl) {
      return SemanticToken{lsp::SemanticTokenTypes::kFunction, lsp::SemanticTokenModifiers::kDeclaration};
    }
    return SemanticToken{lsp::SemanticTokenTypes::kVariable};
  }
  if (sym->Flags() & core::semantic::SymbolFlags::kFunction) {
    if (ident->parent->nkind == ast::NodeKind::FuncDecl) {
      return SemanticToken{lsp::SemanticTokenTypes::kFunction, lsp::SemanticTokenModifiers::kDeclaration};
    }
    return SemanticToken{lsp::SemanticTokenTypes::kFunction};
  }
  if (sym->Flags() & core::semantic::SymbolFlags::kVariable) {
    const auto* decl = sym->Declaration();
    if (decl->nkind == ast::NodeKind::Declarator) {
      const auto* vd = decl->As<ast::nodes::Declarator>()->parent->As<ast::nodes::ValueDecl>();
      if (vd->kind && vd->kind->kind != ast::TokenKind::VAR) {  // modulepar+const, todo: refactor
        return SemanticToken{lsp::SemanticTokenTypes::kVariable,
                             lsp::SemanticTokenModifiers::kDefinition | lsp::SemanticTokenModifiers::kReadonly};
      }
      return SemanticToken{lsp::SemanticTokenTypes::kVariable, lsp::SemanticTokenModifiers::kDeclaration};
    }
    return SemanticToken{lsp::SemanticTokenTypes::kVariable};
  }
  if (sym->Flags() & core::semantic::SymbolFlags::kArgument) {
    if (ident->parent->nkind == ast::NodeKind::FormalPar) {
      return SemanticToken{lsp::SemanticTokenTypes::kParameter, lsp::SemanticTokenModifiers::kDeclaration};
    }
    return SemanticToken{lsp::SemanticTokenTypes::kParameter};
  }
  if (sym->Flags() & (core::semantic::SymbolFlags::kComponent | core::semantic::SymbolFlags::kClass)) {
    return SemanticToken{lsp::SemanticTokenTypes::kClass};
  }
  if (sym->Flags() & core::semantic::SymbolFlags::kEnum) {
    return SemanticToken{lsp::SemanticTokenTypes::kEnum};
  }
  if (sym->Flags() & core::semantic::SymbolFlags::kEnumMember) {
    return SemanticToken{lsp::SemanticTokenTypes::kEnummember};
  }
  if (sym->Flags() & core::semantic::SymbolFlags::kStructural) {
    return SemanticToken{lsp::SemanticTokenTypes::kStruct};
  }
  if (sym->Flags() & core::semantic::SymbolFlags::kField) {
    return SemanticToken{lsp::SemanticTokenTypes::kType, lsp::SemanticTokenModifiers::kDeclaration};
  }
  if (sym->Flags() & core::semantic::SymbolFlags::kSubtype) {
    return SemanticToken{lsp::SemanticTokenTypes::kType};
  }
  if (sym->Flags() & core::semantic::SymbolFlags::kPort) {
    return SemanticToken{lsp::SemanticTokenTypes::kClass};
  }
  if (sym->Flags() & core::semantic::SymbolFlags::kType) {
    return SemanticToken{lsp::SemanticTokenTypes::kType};
  }
  if (sym->Flags() & core::semantic::SymbolFlags::kImportedModule) {
    return SemanticToken{lsp::SemanticTokenTypes::kNamespace};
  }

  return std::nullopt;
}
}  // namespace

lsp::SemanticTokens CollectSemanticTokensInRange(const core::SourceFile& file, const ast::Range& requested_range) {
  if (!file.module) {
    return {};
  }

  lsp::SemanticTokens result;
  lsp::Position lastpos = {.line = 0, .character = 0};
  const auto write_token = [&](const ast::Range& range, const SemanticToken& tok) {
    const auto pos = conv::ToLSPPosition(file.ast.lines.Translate(range.begin));

    const auto relline = pos.line - lastpos.line;
    if (relline != 0) {
      lastpos.character = 0;
    }
    result.data.insert(result.data.end(),  //
                       {
                           relline,
                           pos.character - lastpos.character,
                           range.Length(),
                           static_cast<std::uint32_t>(tok.type),
                           static_cast<std::uint32_t>(tok.modifiers),
                       });

    lastpos = pos;
  };

  const auto overlaps = [](const ast::Range& a, const ast::Range& b) {
    return std::max(a.begin, b.begin) <= std::min(a.end, b.end);
  };

  const core::semantic::Scope* scope{nullptr};
  core::semantic::InspectScope(
      file.module->scope,
      [&](const core::semantic::Scope* scope_under_inspection) {
        scope = scope_under_inspection;
      },
      [&](const ast::Node* n) -> bool {
        if (!overlaps(requested_range, n->nrange)) {
          return false;
        }
        switch (n->nkind) {
          case ast::NodeKind::Ident: {
            if (const auto semtok = HighlightIdent(&file, scope, n->As<ast::nodes::Ident>())) {
              write_token(n->nrange, *semtok);
            }
            return false;
          }
          default: {
            return true;
          }
        }
      });

  return result;
}
}  // namespace vanadium::ls::detail
