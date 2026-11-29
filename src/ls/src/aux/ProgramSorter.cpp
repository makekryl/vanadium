#include "vanadium/ls/aux/ProgramSorter.h"

#include <cstdint>
#include <unordered_map>
#include <vector>

#include <vanadium/core/Program.h>

namespace vanadium::ls::aux {

namespace {
enum class VisitState : std::uint8_t {
  kUnvisited,
  kVisiting,
  kVisited,
};

bool dfs(core::Program* curr, std::unordered_map<core::Program*, VisitState>& state,
         std::vector<core::Program*>& sorted) {
  state[curr] = VisitState::kVisiting;

  for (auto* dep : curr->References()) {
    auto it = state.find(dep);
    if (it == state.end()) {
      continue;
    }

    if (it->second == VisitState::kVisiting) {
      return false;  // cycle
    }
    if (it->second == VisitState::kUnvisited) {
      if (!dfs(dep, state, sorted)) {
        return false;
      }
    }
  }

  state[curr] = VisitState::kVisited;
  sorted.push_back(curr);
  return true;
}

}  // namespace

std::optional<std::vector<core::Program*>> SortPrograms(std::span<core::Program* const> programs) {
  std::unordered_map<core::Program*, VisitState> state;
  state.reserve(programs.size());
  for (auto* p : programs) {
    state[p] = VisitState::kUnvisited;
  }

  std::vector<core::Program*> sorted;
  sorted.reserve(programs.size());

  for (auto* p : programs) {
    if (state[p] == VisitState::kUnvisited) {
      if (!dfs(p, state, sorted)) {
        return std::nullopt;
      }
    }
  }

  return sorted;
}

}  // namespace vanadium::ls::aux
