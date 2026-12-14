#pragma once

#include "stats.hpp"
#include "policies/lru.hpp"

#include <cstddef>
#include <functional>

namespace cachekit {

// Default cache implementation. Cache uses least-recently-used eviction;
// use LruCache directly when you want to name the policy explicitly.
template <typename Key, typename Value, typename Hash = std::hash<Key>,
          typename KeyEqual = std::equal_to<Key>>
using Cache = LruCache<Key, Value, Hash, KeyEqual>;

} // namespace cachekit
