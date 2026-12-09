#include <filesystem>

#include <LSProtocol.h>

#include <vanadium/core/Program.h>
#include <vanadium/lib/Arena.h>
#include <vanadium/lib/ArenaString.h>
#include <vanadium/lib/concurrency/TaskArena.h>
#include <vanadium/tooling/Filesystem.h>
#include <vanadium/tooling/Project.h>
#include <vanadium/tooling/Solution.h>
#include <vanadium/tooling/impl/SystemFS.h>

#include "vanadium/ls/LanguageServerClientMessaging.h"
#include "vanadium/ls/LanguageServerContext.h"
#include "vanadium/ls/LanguageServerLogger.h"
#include "vanadium/ls/LanguageServerMethods.h"
#include "vanadium/ls/LanguageServerTestFlags.h"
#include "vanadium/ls/LanguageServerTools.h"
#include "vanadium/ls/LsMethodImpl.h"
#include "vanadium/ls/aux/SemanticTokensLegend.h"

VLS_METHOD_REGISTRATOR(initialize)

namespace vanadium::ls {

namespace testflags {
const char* version_name{"unknown"};
bool do_not_skip_full_analysis{false};
}  // namespace testflags

rpc::ExpectedResult<lsp::InitializeResult> methods::initialize::invoke(LsContext& ctx,
                                                                       const lsp::InitializeParams& params) {
  if (params.workspaceFolders) {
    const auto& folders = *params.workspaceFolders;

    // TODO
    const auto prefix_size = std::string_view{"file://"}.size();
    const std::filesystem::path root_directory{folders[0].uri.substr(prefix_size, folders[0].uri.size() - prefix_size)};

    const auto manifest_path = root_directory / tooling::Project::kManifestFilename;
    const auto precommit = [&](tooling::Solution& solution) {
      if (testflags::do_not_skip_full_analysis) {
        return;
      }
      for (auto& proj : solution.Projects()) {
        for (const auto& file : proj.program.Files() | std::views::values) {
          const_cast<core::SourceFile&>(file).skip_analysis = true;
        }
      }
    };
    auto result = [&] {
      const auto root_dir_path = tooling::fs::Root<tooling::fs::SystemFS>(root_directory.string());
      if (std::filesystem::exists(manifest_path)) {
        return tooling::Solution::Load(std::move(root_dir_path), precommit);
      }
      VLS_WARN("Manifest file does not exist, treating the entire workspace as a single project");
      return tooling::Solution::Load(tooling::Project(std::move(root_dir_path), "",
                                                      tooling::ProjectManifest{
                                                          .root = true,
                                                          .project =
                                                              {
                                                                  .name = "<root>",
                                                              },
                                                      }),
                                     precommit);
    }();
    if (result.has_value()) {
      ctx.solution = std::make_unique<tooling::Solution>(std::move(*result));
    } else {
      const auto& err_message = result.error().String();
      VLS_ERROR("Failed to load solution: {}", err_message);
      clientMessaging::ShowMessage(
          ctx, lsp::ShowMessageRequestParams{
                   .type = lsp::MessageType::kError,
                   .message = lib::ArenaFmt(ctx.TemporaryArena(), "Solution initialization failed:\n{}", err_message),
               });
    }
  }

  if (ctx.solution) {
    const auto& solution = *ctx.solution;
    VLS_INFO("Loaded solution with {} projects", solution.Projects().size());
    std::size_t total_units{0};
    for (const auto& project : solution.Projects()) {
      const std::size_t units = project.program.Files().size();
      total_units += units;
      VLS_INFO(" * '{}' [{}]: {} units", project.Name(), project.Directory().base_path, units);
    }
    VLS_INFO(" # Total units: {}", total_units);

    SetupTools(ctx);
  }

  const auto ext_lifetime = [&](std::vector<std::string>&& v) {
    // ugly but the generated lsp structs use string_view so we have to extend the strings lifetime smh
    std::vector<std::string_view> result;
    result.reserve(v.size());
    auto& arena = ctx.TemporaryArena();
    for (auto& s : v) {
      result.push_back(arena.Take(std::move(s)));
    }
    return result;
  };

  return lsp::InitializeResult{
      .capabilities =
          lsp::ServerCapabilities{
              .textDocumentSync = lsp::TextDocumentSyncKind::kFull,
              .completionProvider =
                  lsp::CompletionOptions{
                      .triggerCharacters = {{"."}},
                      .resolveProvider = true,
                  },
              .hoverProvider = true,
              .signatureHelpProvider =
                  lsp::SignatureHelpOptions{
                      .triggerCharacters = {{"(", ")", "{", "}", "<", ">", ","}},
                  },
              .definitionProvider = true,
              .typeDefinitionProvider = true,
              .referencesProvider = true,
              .documentHighlightProvider = true,
              .documentSymbolProvider = true,
              .codeActionProvider = true,
              .documentFormattingProvider = lsp::DocumentFormattingOptions{},
              .renameProvider = true,
              .semanticTokensProvider =
                  lsp::SemanticTokensOptions{
                      .legend =
                          lsp::SemanticTokensLegend{
                              .tokenTypes = ext_lifetime(aux::BuiltinSemanticTokenTypes()),
                              .tokenModifiers = ext_lifetime(aux::BuiltinSemanticTokenModifiers()),
                          },
                      .range = true,
                      .full =
                          lsp::SemanticTokensFullDelta{
                              .delta = true,
                          },
                  },
              .inlayHintProvider =
                  lsp::InlayHintOptions{
                      .resolveProvider = true,
                  },
              // .diagnosticProvider =
              //     lsp::DiagnosticOptions{
              //         .identifier = "vanadium",
              //         .interFileDependencies = true,
              //     },
          },
      .serverInfo =
          lsp::ServerInfo{
              .name = "vanadiumd",
              .version = testflags::version_name,
          },
  };
}

}  // namespace vanadium::ls
