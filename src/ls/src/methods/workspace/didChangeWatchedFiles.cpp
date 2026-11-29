#include <unordered_map>
#include <utility>

#include <magic_enum/magic_enum.hpp>

#include <LSProtocol.h>

#include <vanadium/core/Program.h>
#include <vanadium/tooling/Solution.h>

#include "vanadium/ls/LanguageServerContext.h"
#include "vanadium/ls/LanguageServerLogger.h"
#include "vanadium/ls/LanguageServerMethods.h"
#include "vanadium/ls/LanguageServerSession.h"
#include "vanadium/ls/LsMethodImpl.h"
#include "vanadium/ls/aux/ProgramSorter.h"

VLS_METHOD_REGISTRATOR(workspace::didChangeWatchedFiles)

namespace vanadium::ls {

namespace {
enum class ProgramFileAction : std::uint8_t {
  kUpdate,
  kDrop,
};

[[nodiscard]] std::optional<std::pair<core::Program*, std::pair<ProgramFileAction, std::string>>> ResolveChange(
    LsContext& ctx, const lsp::FileEvent& event) {
  VLS_INFO("{}: '{}'", magic_enum::enum_name(event.type), event.uri);

  auto resolution = ctx.ResolveFileUri(event.uri);
  if (!resolution) {
    return std::nullopt;
  }

  auto& [project, path] = *resolution;
  auto& program = project.program;

  const auto action = [&](ProgramFileAction a) {
    return std::make_pair(&program, std::make_pair(a, std::move(path)));
  };

  switch (event.type) {
    case lsp::FileChangeType::kCreated:
    case lsp::FileChangeType::kChanged: {
      return action(ProgramFileAction::kUpdate);
    }
    case lsp::FileChangeType::kDeleted: {
      if (!program.GetFile(path)) {
        VLS_WARN("Received lsp::FileEvent with type kDeleted for unknown file: '{}'", path);
        return std::nullopt;
      }
      return action(ProgramFileAction::kDrop);
    }
    default:
      VLS_ERROR("Bad lsp::FileEvent type: {}", std::to_underlying(event.type));
      return std::nullopt;
  }
}
}  // namespace

void methods::workspace::didChangeWatchedFiles::invoke(LsContext& ctx, const lsp::DidChangeWatchedFilesParams& params) {
  ctx.LockData([&](LsSessionRef) {
    std::unordered_map<core::Program*, std::vector<std::pair<ProgramFileAction, std::string>>> affected;
    for (const auto& change : params.changes) {
      if (auto result = ResolveChange(ctx, change)) {
        auto& [tgt_program, action] = *result;
        affected[tgt_program].emplace_back(std::move(action));
      }
    }

    // TODO: use the more elegant way after clang update
    // auto programs = affected_files | std::views::keys | std::ranges::to<std::vector>();
    auto programs = std::ranges::to<std::vector>(affected | std::views::keys);
    if (auto sorted_programs = aux::SortPrograms(programs)) {
      programs = std::move(*sorted_programs);
    } else {
      // is it even possible?
      VLS_WARN("Topological sort of affected programs has failed");
    }

    const auto read_file = [&](const std::string& path, std::string& srcbuf) -> void {
      const auto res = ctx.solution->Directory().ReadFile(path, [&](std::size_t size) {
        srcbuf.resize(size);
        return srcbuf.data();
      });
      if (!res) [[unlikely]] {
        VLS_ERROR("Failed to read file '{}': '{}'", path, res.error().String());
      }
    };

    for (auto* program : programs) {
      const auto& items = affected.at(program);
      program->Commit([&](auto& modify) {
        for (const auto& [action, path] : items) {
          switch (action) {
            case ProgramFileAction::kUpdate:
              modify.update(path, read_file);
              break;
            case ProgramFileAction::kDrop:
              modify.drop(path);
              break;
          }
        }
      });
    }
  });
}
}  // namespace vanadium::ls
