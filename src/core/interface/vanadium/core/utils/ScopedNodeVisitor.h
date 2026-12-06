#pragma once

#include <vanadium/ast/ASTNodes.h>
#include <vanadium/ast/ASTTypes.h>
#include <vanadium/lib/ScopedValue.h>

#include "vanadium/core/Semantic.h"

namespace vanadium::core {
namespace semantic {

class ScopeInspector {
 public:
  void InspectScope(const Scope* scope, std::predicate<const ast::Node*> auto&& visit) {
    const auto& children = scope->GetChildren();

    lib::ScopedValue guard{frame_, Frame{
                                       .scope = scope,
                                       .child_it = children.cbegin(),
                                       .child_end = children.cend(),
                                   }};

    if (visit(scope->Container())) {
      scope->Container()->Accept([this, &visit](const ast::Node* n) {
        if (frame_.child_it != frame_.child_end) {
          const Scope* child = *frame_.child_it;

          if (child->Container()->nrange.Contains(n->nrange)) {
            ScopedVisit(child->Container(), visit);
            return false;
          }
        }

        return visit(n);
      });
    }
  }

  void ScopedVisit(const ast::Node* node, std::predicate<const ast::Node*> auto&& visit) {
    assert(frame_.child_it != frame_.child_end);

    const Scope* child = *frame_.child_it;
    assert(child->Container()->Contains(node));

    ++frame_.child_it;
    InspectScope(child, visit);
  }

  [[nodiscard]] const Scope* CurrentScope() const {
    return frame_.scope;
  }

 private:
  using ChildIterator = decltype(std::declval<const Scope&>().GetChildren().cbegin());

  struct Frame {
    const Scope* scope{nullptr};
    ChildIterator child_it;
    ChildIterator child_end;
  } frame_{};
};

}  // namespace semantic
}  // namespace vanadium::core
