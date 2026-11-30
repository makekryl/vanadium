#pragma once

#include <cassert>
#include <cstddef>
#include <list>
#include <unordered_map>

namespace vanadium::lib {

template <typename K, typename V>
class LruCache {
 public:
  explicit LruCache(std::size_t capacity) : capacity_(capacity) {
    assert(capacity > 0);
    cache_.reserve(capacity);
  }

  V* get(const K& key) {
    auto it = cache_.find(key);
    if (it == cache_.end()) {
      return nullptr;
    }

    items_.splice(items_.begin(), items_, it->second);
    return &it->second->second;
  }

  V& put(const K& key, V value) {
    auto it = cache_.find(key);

    if (it != cache_.end()) {
      it->second->second = std::move(value);
      items_.splice(items_.begin(), items_, it->second);
      return it->second->second;
    }

    if (cache_.size() == capacity_) {
      cache_.erase(items_.back().first);
      items_.pop_back();
    }

    auto& inserted_pair = items_.emplace_front(key, std::move(value));
    cache_.emplace(items_.front().first, items_.begin());
    return inserted_pair.second;
  }

  bool evict(const K& key) {
    auto it = cache_.find(key);
    if (it == cache_.end()) {
      return false;
    }

    items_.erase(it->second);
    cache_.erase(it);

    return true;
  }

 private:
  std::size_t capacity_;
  std::list<std::pair<K, V>> items_;
  std::unordered_map<K, typename decltype(items_)::iterator> cache_;
};

}  // namespace vanadium::lib
