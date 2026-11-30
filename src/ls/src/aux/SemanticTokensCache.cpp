#include "vanadium/ls/aux/SemanticTokensCache.h"

#include <string>

#include <LSProtocol.h>

namespace vanadium::ls::aux {

namespace {
constexpr auto kCacheCapacity = 3;

// TODO: generify & merge w/ format?
std::vector<lsp::SemanticTokensEdit> ComputeSemanticTokensDelta(const detail::SemanticTokensVec& old_v,
                                                                const detail::SemanticTokensVec& new_v) {
  const std::size_t old_size = old_v.size();
  const std::size_t new_size = new_v.size();

  std::size_t prefix_len = 0;
  while (prefix_len < old_size && prefix_len < new_size && old_v[prefix_len] == new_v[prefix_len]) {
    ++prefix_len;
  }

  if (prefix_len == old_size && prefix_len == new_size) {
    return {};
  }

  std::size_t suffix_len = 0;
  while (suffix_len < (old_size - prefix_len) && suffix_len < (new_size - prefix_len) &&
         old_v[old_size - 1 - suffix_len] == new_v[new_size - 1 - suffix_len]) {
    ++suffix_len;
  }

  return {
      lsp::SemanticTokensEdit{
          .start = static_cast<uint32_t>(prefix_len),
          .deleteCount = static_cast<uint32_t>(old_size - prefix_len - suffix_len),
          .data = detail::SemanticTokensVec(new_v.begin() + prefix_len, new_v.end() - suffix_len),
      },
  };
}
}  // namespace

SemanticTokensCache::SemanticTokensCache() : cache_{kCacheCapacity} {}

std::string SemanticTokensCache::NextResultId() {
  return std::to_string(result_id_counter_++);
}

lsp::SemanticTokens SemanticTokensCache::StoreFull(const core::SourceFile& file, detail::SemanticTokensVec&& tokens) {
  auto& snapshot = cache_.put(&file, {
                                         .result_id = NextResultId(),
                                         .data = std::move(tokens),
                                     });
  return {
      .resultId = snapshot.result_id,
      .data = snapshot.data,
  };
}
std::expected<lsp::SemanticTokensDelta, lsp::SemanticTokens> SemanticTokensCache::ComputeDelta(
    const core::SourceFile& file, std::string_view previous_result_id, detail::SemanticTokensVec&& new_tokens) {
  if (auto* snapshot = cache_.get(&file); snapshot && snapshot->result_id == previous_result_id) {
    auto edits = ComputeSemanticTokensDelta(snapshot->data, new_tokens);
    snapshot->result_id = NextResultId();
    snapshot->data = std::move(new_tokens);
    return lsp::SemanticTokensDelta{
        .resultId = snapshot->result_id,
        .edits = std::move(edits),
    };
  }
  return std::unexpected{StoreFull(file, std::move(new_tokens))};
}

void SemanticTokensCache::Evict(const core::SourceFile& file) {
  cache_.evict(&file);
}

}  // namespace vanadium::ls::aux
