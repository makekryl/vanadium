#include "vanadium/ls/detail/References.h"

#include <algorithm>
#include <memory>
#include <unordered_set>

#include <vanadium/ast/AST.h>
#include <vanadium/ast/ASTNodes.h>
#include <vanadium/ast/utils/ASTUtils.h>
#include <vanadium/core/Program.h>
#include <vanadium/core/Semantic.h>
#include <vanadium/core/TypeChecker.h>
#include <vanadium/core/utils/SemanticUtils.h>
#include <vanadium/lib/concurrency/Algorithm.h>

#include "vanadium/ls/LanguageServerLogger.h"
#include "vanadium/ls/detail/Definition.h"

namespace vanadium::ls::detail {

namespace {
const ast::nodes::Ident* GetDeclarationIdent(const core::semantic::Symbol* sym) {
  const auto* decl = sym->Declaration();
  if (!decl) {
    return nullptr;
  }

  const auto* decl_name_ident = [&] -> const ast::Node* {
    switch (decl->nkind) {
      case ast::NodeKind::Declarator:
        return std::addressof(*decl->As<ast::nodes::Declarator>()->name);
      case ast::NodeKind::FormalPar:
        return std::addressof(*decl->As<ast::nodes::FormalPar>()->name);
      default:
        return decl;
    }
  }();
  if (decl_name_ident->nkind == ast::NodeKind::Ident) {
    return decl_name_ident->As<ast::nodes::Ident>();
  }
  return nullptr;
}

// for the locally bound symbols, i.e. a dumb by-name comparison is sufficient
void VisitLocalReferences(const core::SourceFile* file, const core::semantic::Scope* scope, std::string_view name,
                          lib::Consumer<const ast::Node*> accept) {
  scope->Container()->Accept([&](this auto&& self, const ast::Node* n) {
    if (n->nkind == ast::NodeKind::AssignmentExpr) {
      const auto* ae = n->As<ast::nodes::AssignmentExpr>();
      if (ae->parent->nkind == ast::NodeKind::CompositeLiteral || ae->parent->nkind == ast::NodeKind::ParenExpr) {
        ast::Inspect(ae->value, self);
        return false;
      }
      return true;
    }

    if (n->nkind == ast::NodeKind::SelectorExpr) {
      n = ast::utils::TraverseSelectorExpressionStart(n->As<ast::nodes::SelectorExpr>());
    }
    if (n->nkind != ast::NodeKind::Ident) {
      return true;
    }

    if (/*n != decl &&*/ file->Text(n) == name) {
      accept(n);
    }

    return true;
  });
}

void VisitTypeReferencesInFile(const core::semantic::Symbol* type_sym, const core::SourceFile* sf,
                               lib::Consumer<const ast::Node*> accept) {
  const std::string_view type_name = type_sym->GetName();
  const bool is_anon = type_sym->Flags() & core::semantic::SymbolFlags::kAnonymous;

  const auto try_consume = [&](const ast::nodes::Expr* expr) {
    switch (expr->nkind) {
      case ast::NodeKind::Ident: {
        // for anon types dumb name comparing is useless
        if (!is_anon) {
          if (type_name == sf->Text(expr)) {
            accept(expr);
          }
        }
        break;
      }
      case ast::NodeKind::SelectorExpr: {
        if (core::checker::ResolveExprSymbol(sf, sf->module->scope, expr).sym == type_sym) {
          accept(expr);
        }
        break;
      }
      default:  // ???
        break;
    }
  };
  sf->ast.root->Accept([&](const ast::Node* n) {
    switch (n->nkind) {
      case ast::NodeKind::Field: {
        const auto* m = n->As<ast::nodes::Field>();
        if (const auto* t = m->type->Maybe<ast::nodes::RefSpec>()) {
          try_consume(t->x);
        }
        return false;
      }
      case ast::NodeKind::FormalPar: {
        const auto* m = n->As<ast::nodes::FormalPar>();
        try_consume(m->type);
        return false;
      }
      case ast::NodeKind::ValueDecl: {
        const auto* m = n->As<ast::nodes::ValueDecl>();
        try_consume(m->type);
        return false;
      }
      case ast::NodeKind::BinaryExpr: {
        const auto* m = n->As<ast::nodes::BinaryExpr>();
        if (m->op.kind == ast::TokenKind::COLON) {
          // TODO: distinct node?
          try_consume(m->x);
        }
        return true;
      }
      default: {
        return true;
      }
    }
    return true;
  });
}

void VisitComponentAugmentedScopesInFile(const core::semantic::Symbol* comp_sym, const core::SourceFile* sf,
                                         lib::Consumer<const core::semantic::Scope*> accept) {
  for (const auto* scope : sf->module->scope->GetChildren()) {
    if (std::ranges::contains(scope->augmentation, &comp_sym->OriginatedScope()->symbols)) {
      accept(scope);
    }
  }
}

void VisitTopLevelVarsReferencesInFile(const core::semantic::Symbol* sym, const core::SourceFile* sf,
                                       lib::Consumer<const ast::Node*> accept) {
  sf->ast.root->Accept([&](const ast::Node* n) {
    switch (n->nkind) {
      case ast::NodeKind::Ident: {
        const auto* m = n->As<ast::nodes::Ident>();
        if (core::checker::ResolveExprSymbol(sf, sf->module->scope, m).sym == sym) {
          accept(m);
        }
        return false;
      }
      default:
        return true;
    }
  });
}

void VisitFunctionReferencesInFile(const core::semantic::Symbol* func_sym, const core::SourceFile* sf,
                                   lib::Consumer<const ast::Node*> accept) {
  const bool is_template_decl = func_sym->Flags() & core::semantic::kTemplate;

  sf->ast.root->Accept([&](this auto&& self, const ast::Node* n) {
    switch (n->nkind) {
      case ast::NodeKind::Ident: {
        const auto* m = n->As<ast::nodes::Ident>();
        if (is_template_decl) {
          // can be used without arguments
          if (core::checker::ResolveExprSymbol(sf, sf->module->scope, m).sym == func_sym) {
            accept(m);
          }
        }
        return false;
      }
      case ast::NodeKind::CallExpr: {
        const auto* m = n->As<ast::nodes::CallExpr>();
        if (core::checker::ResolveExprSymbol(sf, sf->module->scope, m->fun).sym == func_sym) {
          accept(m->fun);
        }
        ast::Inspect(m->args, self);
        return false;
      }
      case ast::NodeKind::StructTypeDecl:
      case ast::NodeKind::EnumTypeDecl:
      case ast::NodeKind::PortTypeDecl:
      case ast::NodeKind::ComponentTypeDecl:
      case ast::NodeKind::SelectorExpr:  // TODO: remove this when class functions lookup is implemented
        return false;
      default:
        return true;
    }
  });
}

template <typename TResultItem>
void PerformProjectWideSearch(const core::semantic::Symbol* sym, const auto& search, const auto& make_consumer) {
  if (!sym->Declaration()) {
    return;
  }
  const auto* sf = ast::utils::SourceFileOf(sym->Declaration());
  search(sym, sf, make_consumer(sf));

  // btw maybe it's cheaper to track fully analyzed files rather than the lazily analyzed ones
  std::vector<core::SourceFile*> analyzed_files;
  {
    // NOTE: we can't just use sf->module->dependents there because for the lazily analyzed modules actual
    //       dependencies are not known yet
    std::unordered_set<core::Program*> affected_programs;
    sf->program->VisitOwnAndDependentModules([&](const core::ModuleDescriptor& mod) {
      // TODO: check the similar hack in didOpen, try to get rid of it / wrap in something
      if (mod.sf->skip_analysis) {
        analyzed_files.emplace_back(const_cast<core::SourceFile*>(mod.sf))->skip_analysis = false;
        affected_programs.emplace(mod.sf->program);
      }
      return true;
    });
    VLS_INFO("Running full analysis on previously shallowly checked {} files in {} programs", analyzed_files.size(),
             affected_programs.size());
    // TODO: use ProgramSorter
    for (auto* program : affected_programs) {
      program->Commit([](auto&) {});
    }
  }

  const auto results = lib::concurrency::ParallelMap(sf->module->dependents, [&](const core::ModuleDescriptor* mod) {
    std::vector<TResultItem> local_results;
    search(sym, mod->sf, [&](const auto& rn) {
      local_results.emplace_back(rn);
    });
    return std::make_pair(mod->sf, local_results);
  });
  for (const auto& [sf, file_results] : results) {
    const auto& consumer = make_consumer(sf);
    for (const auto* rn : file_results) {
      consumer(rn);
    }
  }

  for (auto* asf : analyzed_files) {
    asf->skip_analysis = true;
  }
}
}  // namespace

void VisitReferences(const core::SourceFile* file, SymbolSearchResult symres, ReferencesVisitParams params,
                     lib::Consumer<const core::SourceFile*, const ast::Node*> accept) {
  const auto wide_search = [&]<typename TResultItem = const ast::Node*>(const core::semantic::Symbol* sym,
                                                                        const auto& search, const auto& make_consumer) {
    if (!params.global_search) {
      search(sym, file, make_consumer(file));
    } else {
      PerformProjectWideSearch<TResultItem>(sym, search, make_consumer);
    }
  };

  if (symres.node->nkind != ast::NodeKind::Ident) {
    // TODO: use the name ident inside StructTypeDecl, ...
    return;
  }

  if (params.include_declaration) {
    if (const auto* decl_ident = GetDeclarationIdent(symres.type.sym)) {
      const auto* decl_file = ast::utils::SourceFileOf(decl_ident);
      if (params.global_search || decl_file == file) {
        accept(decl_file, decl_ident);
      }
    }
  }

  const auto accept_from_file = [&accept](const core::SourceFile* sf) {
    return [&accept, sf](const ast::Node* m) {
      accept(sf, m);
    };
  };

  const auto name = symres.type->GetName();

  if (!symres.scope) {
    VLS_WARN("Scope not found");
    return;
  }

  if (symres.type->Flags() & core::semantic::SymbolFlags::kArgument) {
    VisitLocalReferences(file, core::semantic::utils::FindScope(symres.scope, symres.node), name,
                         accept_from_file(file));
    return;
  }
  if (symres.type->Flags() & core::semantic::SymbolFlags::kVariable) {
    if (ast::utils::GetPredecessor<ast::nodes::BlockStmt>(symres.node)) {
      VisitLocalReferences(file, core::semantic::utils::FindScope(symres.scope, symres.node), name,
                           accept_from_file(file));
    } else {
      wide_search(symres.type.sym, VisitTopLevelVarsReferencesInFile, [&](const auto* sf) {
        return accept_from_file(sf);
      });
      return;
    }
    return;
  }
  if (symres.type->Flags() & core::semantic::SymbolFlags::kField) {
    // things are starting to become not so easy...
    if (const auto* comp_node = ast::utils::GetPredecessor<ast::nodes::ComponentTypeDecl>(symres.type->Declaration())) {
      const auto* comp_file = ast::utils::SourceFileOf(symres.type->Declaration());
      const auto comp_name = comp_file->Text(*comp_node->name);
      const auto* comp_sym = comp_file->module->scope->ResolveDirect(comp_name);
      if (!comp_sym) {
        VLS_WARN("Failed to find symbol '{}' in file '{}'", comp_name, comp_file->path);
        return;
      }
      if (!(comp_sym->Flags() & core::semantic::SymbolFlags::kComponent)) {
        VLS_WARN("Symbol '{}' is not a component", comp_sym->GetName());
        return;
      }
      // todo: dive into classes (their methods can have "runs on")
      wide_search.operator()<const core::semantic::Scope*>(
          comp_sym, VisitComponentAugmentedScopesInFile, [&](const auto* sf) {
            return [&, sf](const core::semantic::Scope* augmented_scope) {
              VisitLocalReferences(sf, augmented_scope, name, accept_from_file(sf));
            };
          });
      return;
    }

    if ([[maybe_unused]] const auto* class_node = ast::utils::GetPredecessor<ast::nodes::ClassTypeDecl>(symres.node)) {
      VLS_WARN("The symbol is a class member, not supported yet");
      return;
    }
  }
  if (symres.type->Flags() & core::semantic::SymbolFlags::kType) {
    wide_search(symres.type.sym, VisitTypeReferencesInFile, [&](const auto* sf) {
      return accept_from_file(sf);
    });
    return;
  }
  if (symres.type->Flags() & (core::semantic::SymbolFlags::kFunction | core::semantic::SymbolFlags::kTemplate)) {
    wide_search(symres.type.sym, VisitFunctionReferencesInFile, [&](const auto* sf) {
      return accept_from_file(sf);
    });
    return;
  }
}

}  // namespace vanadium::ls::detail
