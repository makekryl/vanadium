#include "vanadium/ls/detail/SemanticTokens.h"

#include <concepts>
#include <memory>
#include <optional>
#include <utility>

#include <LSProtocol.h>

#include <vanadium/ast/AST.h>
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

static_assert(
    std::is_same_v<SemanticTokensVec::value_type, decltype(std::declval<lsp::SemanticTokens>().data)::value_type>);

namespace {
struct SemanticToken {
  lsp::SemanticTokenTypes type;
  lsp::SemanticTokenModifiers modifiers;

  SemanticToken(lsp::SemanticTokenTypes type_,
                lsp::SemanticTokenModifiers modifiers_ = lsp::SemanticTokenModifiers::kUnset)
      : type{type_}, modifiers{modifiers_} {}
};

std::optional<SemanticToken> HighlightSym(const ast::Node* n, const core::checker::InstantiatedType& sym) {
  if (!sym) {
    return std::nullopt;
  }
  if (sym->Flags() & core::semantic::SymbolFlags::kTemplate) {
    return SemanticToken{
        lsp::SemanticTokenTypes::kVariable,
        lsp::SemanticTokenModifiers::kReadonly |
            (n->parent->nkind == ast::NodeKind::TemplateDecl ? lsp::SemanticTokenModifiers::kDeclaration
                                                             : lsp::SemanticTokenModifiers::kUnset),
    };
  }
  if (sym->Flags() & core::semantic::SymbolFlags::kFunction) {
    if (n->parent->nkind == ast::NodeKind::FuncDecl) {
      return SemanticToken{lsp::SemanticTokenTypes::kFunction, n->parent->nkind == ast::NodeKind::FuncDecl
                                                                   ? lsp::SemanticTokenModifiers::kDeclaration
                                                                   : lsp::SemanticTokenModifiers::kUnset};
    }
    return lsp::SemanticTokenTypes::kFunction;
  }
  if (sym->Flags() & core::semantic::SymbolFlags::kVariable) {
    const auto* decl = sym->Declaration();
    if (decl->nkind == ast::NodeKind::Declarator) {
      const auto* vd = decl->As<ast::nodes::Declarator>()->parent->As<ast::nodes::ValueDecl>();
      if (vd->kind) {
        switch (vd->kind->kind) {
          case ast::TokenKind::CONST:
          case ast::TokenKind::MODULEPAR:
            return SemanticToken{lsp::SemanticTokenTypes::kVariable,
                                 lsp::SemanticTokenModifiers::kDefinition | lsp::SemanticTokenModifiers::kReadonly};
          default:
            break;
        }
      }
      return SemanticToken{lsp::SemanticTokenTypes::kVariable, lsp::SemanticTokenModifiers::kDeclaration};
    }
    return lsp::SemanticTokenTypes::kVariable;
  }
  if (sym->Flags() & core::semantic::SymbolFlags::kArgument) {
    if (n->parent->nkind == ast::NodeKind::FormalPar) {
      return SemanticToken{lsp::SemanticTokenTypes::kParameter, lsp::SemanticTokenModifiers::kDeclaration};
    }
    return lsp::SemanticTokenTypes::kParameter;
  }
  if (sym->Flags() & (core::semantic::SymbolFlags::kComponent | core::semantic::SymbolFlags::kClass)) {
    return lsp::SemanticTokenTypes::kClass;
  }
  if (sym->Flags() & core::semantic::SymbolFlags::kEnum) {
    return lsp::SemanticTokenTypes::kEnum;
  }
  if (sym->Flags() & core::semantic::SymbolFlags::kEnumMember) {
    return lsp::SemanticTokenTypes::kEnumMember;
  }
  if (sym->Flags() & core::semantic::SymbolFlags::kStructural) {
    return lsp::SemanticTokenTypes::kStruct;
  }
  if (sym->Flags() & core::semantic::SymbolFlags::kField) {
    return SemanticToken{lsp::SemanticTokenTypes::kType, lsp::SemanticTokenModifiers::kDeclaration};
  }
  if (sym->Flags() & core::semantic::SymbolFlags::kSubtype) {
    return lsp::SemanticTokenTypes::kType;
  }
  if (sym->Flags() & core::semantic::SymbolFlags::kPort) {
    return lsp::SemanticTokenTypes::kClass;
  }
  if (sym->Flags() & core::semantic::SymbolFlags::kType) {
    return lsp::SemanticTokenTypes::kType;
  }
  if (sym->Flags() & core::semantic::SymbolFlags::kImportedModule) {
    return lsp::SemanticTokenTypes::kNamespace;
  }

  return std::nullopt;
}

std::optional<SemanticToken> HighlightIdent(const core::SourceFile* file, const core::semantic::Scope* scope,
                                            const ast::nodes::Ident* ident) {
  switch (ident->parent->nkind) {
    case ast::NodeKind::AssignmentExpr: {
      const auto* ae = ident->parent->As<ast::nodes::AssignmentExpr>();
      if (ident == ae->property) {
        switch (ae->parent->nkind) {
          case ast::NodeKind::CompositeLiteral:
          case ast::NodeKind::ParenExpr:
            return lsp::SemanticTokenTypes::kProperty;
          default:
            break;
        }
      }
      break;
    }

    case ast::NodeKind::Field: {
      const auto* m = ident->parent->As<ast::nodes::Field>();
      if (m->name && std::addressof(*m->name) == ident) {
        return lsp::SemanticTokenTypes::kProperty;
      }
      break;
    }

    case ast::NodeKind::CallExpr:
      if (ident->parent->nkind != ast::NodeKind::EnumTypeDecl) {
        break;
      }
      [[fallthrough]];
    case ast::NodeKind::EnumTypeDecl:
      return lsp::SemanticTokenTypes::kEnumMember;

    default:
      break;
  }

  const auto sym = core::checker::ResolveExprSymbol(file, scope, ident);
  return HighlightSym(ident, sym);
}

class SemanticTokensBuilder {
 public:
  SemanticTokensBuilder(const ast::AST& ast) : ast_{ast} {}

  void Append(const ast::Range& range, const SemanticToken& tok) {
    const auto pos = conv::ToLSPPosition(ast_.lines.Translate(range.begin));

    const auto relline = pos.line - lastpos_.line;
    if (relline != 0) {
      lastpos_.character = 0;
    }
    result_.insert(result_.end(),  //
                   {
                       relline,
                       pos.character - lastpos_.character,
                       range.Length(),
                       static_cast<std::uint32_t>(tok.type),
                       static_cast<std::uint32_t>(tok.modifiers),
                   });

    lastpos_ = pos;
  }

  SemanticTokensVec Build() && {
    return std::move(result_);
  }

 private:
  const ast::AST& ast_;
  lsp::Position lastpos_{.line = 0, .character = 0};
  SemanticTokensVec result_;
};

SemanticTokensVec CollectSemanticTokens(const core::SourceFile& file,
                                        const std::predicate<ast::Range> auto& interesting) {
  if (!file.module) {
    return {};
  }

  SemanticTokensBuilder builder{file.ast};

  core::semantic::ScopeInspector inspector;
  inspector.InspectScope(file.module->scope, [&](this auto&& self, const ast::Node* n) -> bool {
    if (!interesting(n->nrange)) {
      return false;
    }
    switch (n->nkind) {
      case ast::NodeKind::Ident: {
        if (const auto semtok = HighlightIdent(&file, inspector.CurrentScope(), n->As<ast::nodes::Ident>())) {
          builder.Append(n->nrange, *semtok);
        }
        return false;
      }
      case ast::NodeKind::SelectorExpr: {
        const auto* const m = n->As<ast::nodes::SelectorExpr>();

        const ast::Node* head = m;
        while (const auto* se = head->Maybe<ast::nodes::SelectorExpr>()) {
          head = se->x;
        }
        ast::Inspect(head, self);

        for (const ast::Node* cur = head; cur != m; cur = cur->parent) {
          const auto* se = cur->parent->As<ast::nodes::SelectorExpr>();
          if (const auto* ident = se->sel->Maybe<ast::nodes::Ident>()) {
            if (const auto* call = se->parent->Maybe<ast::nodes::CallExpr>(); call && se == call->fun) {
              if (const auto semtok =
                      HighlightSym(ident, core::checker::ResolveExprSymbol(&file, inspector.CurrentScope(), se))) {
                builder.Append(ident->nrange, *semtok);
                continue;
              }
            }
            builder.Append(ident->nrange, lsp::SemanticTokenTypes::kProperty);
          } else {
            ast::Inspect(se->sel, self);
          }
        }

        return false;
      }
      case ast::NodeKind::StructTypeDecl: {
        // 'fields' is out of order in StructTypeDecl
        // because '# keep this order for branchless GetStructFields'
        // thas was the reason of extreme flickering before: if the range
        // included StTypeDecl name, then everything breaked
        // TODO: do benchmarking, maybe branchlessness is practically useless
        const auto* m = n->As<ast::nodes::StructTypeDecl>();
        if (m->name.has_value()) {
          self(std::addressof(*m->name));
        }
        if (m->pars != nullptr) {
          ast::Inspect(m->pars, self);
        }
        for (const auto* mf : m->fields) {
          ast::Inspect(mf, self);
        }
        return false;
      }
      default: {
        return true;
      }
    }
  });

  return std::move(builder).Build();
}
}  // namespace

SemanticTokensVec CollectSemanticTokens(const core::SourceFile& file) {
  return CollectSemanticTokens(file, [&](ast::Range) {
    return true;
  });
}

SemanticTokensVec CollectSemanticTokens(const core::SourceFile& file, const ast::Range& requested_range) {
  return CollectSemanticTokens(file, [&](ast::Range range) {
    return range.Overlaps(requested_range);
  });
}

}  // namespace vanadium::ls::detail
