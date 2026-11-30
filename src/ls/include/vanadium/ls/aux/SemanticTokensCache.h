#pragma once

#include <expected>

#include <vanadium/core/Program.h>
#include <vanadium/lib/LruCache.h>

#include "vanadium/ls/detail/SemanticTokens.h"

#include "LSProtocol.h"

namespace vanadium::ls::aux {

// todo: thread-safety for concurrent lsp
class SemanticTokensCache {
 public:
  SemanticTokensCache();

  lsp::SemanticTokens StoreFull(const core::SourceFile&, detail::SemanticTokensVec&&);
  std::expected<lsp::SemanticTokensDelta, lsp::SemanticTokens> ComputeDelta(const core::SourceFile&,
                                                                            std::string_view previous_result_id,
                                                                            detail::SemanticTokensVec&&);

  void Evict(const core::SourceFile&);

 private:
  std::string NextResultId();

  struct Snapshot {
    std::string result_id;
    detail::SemanticTokensVec data;
  };
  std::size_t result_id_counter_{0};
  lib::LruCache<const core::SourceFile* /* weak! */, Snapshot> cache_;
};

}  // namespace vanadium::ls::aux
