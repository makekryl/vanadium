// clang-format off
#include <LSProtocolGeneric.h>
// clang-format on

#include "vanadium/ls/detail/InlayHint.h"

#include <algorithm>
#include <optional>
#include <string_view>
#include <type_traits>
#include <utility>
#include <variant>

#include <glaze/json.hpp>

#include <LSProtocol.h>

#include <vanadium/ast/ASTNodes.h>
#include <vanadium/ast/ASTTypes.h>
#include <vanadium/ast/utils/ASTUtils.h>
#include <vanadium/core/Program.h>
#include <vanadium/core/Semantic.h>
#include <vanadium/core/TypeChecker.h>
#include <vanadium/core/utils/ScopedNodeVisitor.h>
#include <vanadium/core/utils/SemanticUtils.h>
#include <vanadium/lib/Arena.h>
#include <vanadium/lib/ArenaString.h>
#include <vanadium/tooling/Solution.h>

#include "vanadium/ls/LanguageServerConv.h"
#include "vanadium/ls/LanguageServerSolution.h"
#include "vanadium/ls/detail/Definition.h"

// TODO: maybe track file version
struct InlayHintPayload {  // NOLINT(misc-use-internal-linkage)
  std::string path;
  vanadium::ast::pos_t anchor_pos;
  vanadium::ast::NodeKind node_kind;

  static glz::generic AsJson(InlayHintPayload&& payload) {
    // TODO: find a way to have strongly-typed 'data' on both ends (maybe modify lspgen to produce templates,
    // exposing internal payload structure to the higher levels does not sounds good though - and it will be
    // required to do in such case)
    return {
        {"path", std::move(payload.path)},
        {"apos", payload.anchor_pos},
        {"nk", std::to_underlying(payload.node_kind)},
    };
  }
};
template <>
struct glz::meta<InlayHintPayload> {
  static constexpr std::string_view rename_key(std::string_view key) {
    if (key == "anchor_pos") {
      return "apos";
    }
    if (key == "node_kind") {
      return "nk";
    }
    return key;
  }
};

namespace vanadium::ls::detail {

namespace {

const ast::nodes::FormalPars* GetCallableSymParams(const core::checker::InstantiatedType& sym) {
  return ast::utils::GetCallableDeclParams(sym->Declaration()->As<ast::nodes::Decl>())->As<ast::nodes::FormalPars>();
}

core::checker::InstantiatedType LocateCompositeLiteralTarget(
    const core::SourceFile& file, const core::semantic::Scope* scope, const ast::nodes::CompositeLiteral* m,
    std::optional<core::checker::InstantiatedType> parent_hint = std::nullopt) {
  if (parent_hint.has_value() && !*parent_hint) {
    return core::checker::InstantiatedType::None();
  }
  const auto sym = core::checker::ext::DeduceCompositeLiteralType(
      &file, scope, m, parent_hint.value_or(core::checker::InstantiatedType::None()));
  if (!sym || (sym.depth != 0) || !(sym->Flags() & core::semantic::SymbolFlags::kStructural)) {
    return core::checker::InstantiatedType::None();
  }
  return sym;
}

core::checker::InstantiatedType LocateInlayHintTarget(const core::SourceFile& file, const core::semantic::Scope* scope,
                                                      const ast::Node* n) {
  switch (n->nkind) {
    case ast::NodeKind::CallExpr: {
      const auto* m = n->As<ast::nodes::CallExpr>();
      const auto fun_sym = core::checker::ResolveExprType(&file, scope, m->fun);
      if (!fun_sym ||
          !(fun_sym->Flags() & (core::semantic::SymbolFlags::kFunction | core::semantic::SymbolFlags::kTemplate))) {
        return core::checker::InstantiatedType::None();
      }
      return fun_sym;
    }
    case ast::NodeKind::CompositeLiteral: {
      return LocateCompositeLiteralTarget(file, scope, n->As<ast::nodes::CompositeLiteral>());
    }
    default:
      return core::checker::InstantiatedType::None();
  }
}

void ComputeInlayHints(const core::SourceFile& file, const ast::Node* n, core::checker::InstantiatedType sym,
                       lib::Arena& arena, std::vector<lsp::InlayHint>& out) {
  if (!sym) {
    return;
  }

  const auto add_parameter_inlay_hint = [&](const ast::pos_t pos, std::string_view name) {
    out.emplace_back(lsp::InlayHint{
        .position = conv::ToLSPPosition(file.ast.lines.Translate(pos)),
        .label = lib::FormatStringToArena(arena, "{} := ", name),
        .kind = lsp::InlayHintKind::kParameter,
        .data = InlayHintPayload::AsJson({
            .path = file.path,
            .anchor_pos = n->nrange.begin,
            .node_kind = n->nkind,
        }),
    });
  };

  switch (n->nkind) {
    case ast::NodeKind::CallExpr: {
      const auto* m = n->As<ast::nodes::CallExpr>();

      const bool is_builtin = sym->Flags() & core::semantic::kBuiltin;
      const auto* params = GetCallableSymParams(sym);
      const auto* params_file = ast::utils::SourceFileOf(params);

      for (const auto& [idx, arg] : m->args->list | std::views::enumerate) {
        if (idx >= std::ssize(params->list)) {
          break;
        }

        const auto* param = params->list[idx];
        switch (ast::utils::GetParamDirection(param)) {
          case ast::TokenKind::IN:
            break;
          case ast::TokenKind::OUT:
          case ast::TokenKind::INOUT:
            out.emplace_back(lsp::InlayHint{
                .position = conv::ToLSPPosition(file.ast.lines.Translate(arg->nrange.begin)),
                .label = "&",
                .kind = lsp::InlayHintKind::kParameter,
            });
            break;
          default:
            std::unreachable();
            break;
        }

        if (!is_builtin && arg->nkind != ast::NodeKind::AssignmentExpr) {
          const auto& param_name_opt = param->name;
          if (!param_name_opt) [[unlikely]] {
            break;
          }

          const auto param_name = params_file->Text(*param_name_opt);
          if (param_name == file.Text(arg)) {
            continue;
          }

          add_parameter_inlay_hint(arg->nrange.begin, param_name);
        }
      }

      break;
    }
    case ast::NodeKind::CompositeLiteral: {
      const auto* m = n->As<ast::nodes::CompositeLiteral>();

      const auto* stdecl = sym->Declaration();
      const auto stfields = ast::utils::GetStructFields(stdecl);
      if (!stfields) [[unlikely]] {
        break;
      }

      const auto* stdecl_file = ast::utils::SourceFileOf(stdecl);

      for (const auto& [idx, arg] : m->list | std::views::enumerate) {
        if (idx >= std::ssize(*stfields)) {
          break;
        }
        if (arg->nkind == ast::NodeKind::AssignmentExpr) {
          break;
        }

        const auto& param_name_ident = (*stfields)[idx]->name;
        if (!param_name_ident) [[unlikely]] {
          break;
        }

        const auto param_name = stdecl_file->Text(*param_name_ident);
        if (param_name == file.Text(arg)) {
          continue;
        }

        add_parameter_inlay_hint(arg->nrange.begin, param_name);
      }

      break;
    }
    default:
      break;
  }
}

}  // namespace

std::vector<lsp::InlayHint> CollectInlayHints(const lsp::InlayHintParams& params, const core::SourceFile& file,
                                              lib::Arena& arena) {
  if (!file.module) {
    return {};
  }

  const auto requested_range = conv::FromLSPRange(params.range, file.ast);

  std::vector<lsp::InlayHint> result;

  const core::semantic::Scope* scope{nullptr};
  core::semantic::InspectScope(
      file.module->scope,
      [&](const core::semantic::Scope* scope_under_inspection) {
        scope = scope_under_inspection;
      },
      [&](this auto&& self, const ast::Node* n,
          std::optional<core::checker::InstantiatedType> parent_cl_type = std::nullopt) -> bool {
        if (!n->nrange.Overlaps(requested_range)) {
          return false;
        }
        switch (n->nkind) {
          case ast::NodeKind::CompositeLiteral: {
            const auto* m = n->As<ast::nodes::CompositeLiteral>();
            const auto sym = LocateCompositeLiteralTarget(file, scope, m, parent_cl_type);
            ComputeInlayHints(file, n, sym, arena, result);
            for (const auto* expr : m->list) {
              const auto* item = expr;
              if (const auto* ae = item->Maybe<ast::nodes::AssignmentExpr>()) {
                item = ae->value;
              }
              if (item->nkind == ast::NodeKind::CompositeLiteral) {
                ast::Inspect(item, [&self, sym](const ast::Node* child) {
                  return self(child, sym);
                });
              } else {
                ast::Inspect(item, self);
              }
            }
            return false;
          }
          default: {
            const auto sym = LocateInlayHintTarget(file, scope, n);
            ComputeInlayHints(file, n, sym, arena, result);
            return true;
          }
        }
      });

  return result;
}

std::optional<lsp::InlayHint> ResolveInlayHint(const lsp::InlayHint& original_hint, const tooling::Solution& solution,
                                               lib::Arena& arena) {
  if (!original_hint.data) {
    return std::nullopt;
  }
  const auto payload = glz::read_json<InlayHintPayload>(*original_hint.data);

  const auto* project = solution.ProjectOf(solution.Directory().Join(payload->path));
  if (!project) [[unlikely]] {
    return std::nullopt;
  }
  const auto* file = project->program.GetFile(payload->path);
  if (!file) [[unlikely]] {
    return std::nullopt;
  }

  const auto* n = detail::FindNode(file, original_hint.position);
  if (!n) [[unlikely]] {
    return std::nullopt;
  }

  const ast::Node* container_node = ast::utils::GetNodeAt(file->ast, payload->anchor_pos);
  while (container_node->nkind != static_cast<ast::NodeKind>(payload->node_kind)) {
    container_node = container_node->parent;
    if (!container_node) [[unlikely]] {
      return std::nullopt;
    }
  }

  const auto sym = LocateInlayHintTarget(*file, core::semantic::utils::FindScope(file->module->scope, container_node),
                                         container_node);
  if (!sym) {
    return std::nullopt;
  }

  const auto render = [&](const core::SourceFile* tgt_file, const ast::Range& range) -> lsp::InlayHint {
    lsp::InlayHint rendition{original_hint};

    if (std::holds_alternative<std::string_view>(original_hint.label)) {
      rendition.textEdits = {{lsp::TextEdit{
          .range =
              lsp::Range{
                  .start = original_hint.position,
                  .end = original_hint.position,
              },
          .newText = std::get<std::string_view>(original_hint.label),
      }}};
    }

    rendition.label = std::vector<lsp::InlayHintLabelPart>{{{
        .value = std::get<std::string_view>(rendition.label),
        .location =
            lsp::Location{
                .uri = arena.Take(PathToFileUri(solution, tgt_file->path)),
                .range = conv::ToLSPRange(range, tgt_file->ast),
            },
    }}};

    return rendition;
  };

  switch (container_node->nkind) {
    case ast::NodeKind::CallExpr: {
      const auto* m = container_node->As<ast::nodes::CallExpr>();

      while (n && n->parent != m->args) {
        n = n->parent;
      }

      const auto it = std::ranges::find(m->args->list, n);
      if (it == m->args->list.end()) {  // such cases should not be possible, but check just in case to avoid crash
        return std::nullopt;
      }

      const auto* params = GetCallableSymParams(sym);
      const auto idx = it - m->args->list.begin();
      if (idx >= std::ssize(params->list)) {  //
        return std::nullopt;
      }

      const auto* param = params->list[idx];
      if (!param->name) {
        return std::nullopt;
      }
      const auto* param_file = ast::utils::SourceFileOf(param);

      return render(param_file, param->name->nrange);
    }
    case ast::NodeKind::CompositeLiteral: {
      const auto* m = container_node->As<ast::nodes::CompositeLiteral>();

      const auto stfields = ast::utils::GetStructFields(sym->Declaration());
      if (!stfields) [[unlikely]] {
        break;
      }

      while (n->parent != m) {
        n = n->parent;
      }

      const auto it = std::ranges::find(m->list, n);
      if (it == m->list.end()) {  //
        return std::nullopt;
      }

      const auto idx = it - m->list.begin();
      if (idx >= std::ssize(*stfields)) {  //
        return std::nullopt;
      }

      const auto* field = (*stfields)[idx];
      if (!field->name) {
        return std::nullopt;
      }
      const auto* field_file = ast::utils::SourceFileOf(field);

      return render(field_file, field->name->nrange);
    }
    default:
      break;
  }

  return std::nullopt;
}

}  // namespace vanadium::ls::detail
