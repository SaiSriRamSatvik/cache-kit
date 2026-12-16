#pragma once

#include "cache.hpp"
#include "clock.hpp"
#include "policies/fifo.hpp"
#include "policies/lfu.hpp"
#include "policies/lifo.hpp"
#include "policies/lru.hpp"
#include "policies/mru.hpp"
#include "policies/random.hpp"
#include "policies/ttl.hpp"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace cachekit {

// Construct one of CacheKit's cache implementations by its lowercase name.
template <typename K, typename V>
std::unique_ptr<ICache<K, V>> make_cache(
    const std::string& policy,
    std::size_t capacity,
    std::uint32_t random_seed = 0,
    Duration ttl = Duration::zero(),
    std::shared_ptr<const IClock> clock = std::shared_ptr<const IClock>()) {
    if (policy == "lru") {
        return std::make_unique<LruCache<K, V>>(capacity);
    }
    if (policy == "lfu") {
        return std::make_unique<LfuCache<K, V>>(capacity);
    }
    if (policy == "fifo") {
        return std::make_unique<FifoCache<K, V>>(capacity);
    }
    if (policy == "lifo") {
        return std::make_unique<LifoCache<K, V>>(capacity);
    }
    if (policy == "mru") {
        return std::make_unique<MruCache<K, V>>(capacity);
    }
    if (policy == "random") {
        return std::make_unique<RandomCache<K, V>>(capacity, random_seed);
    }
    if (policy == "ttl") {
        if (ttl <= Duration::zero()) {
            throw std::invalid_argument("TTL cache requires a positive TTL duration");
        }
        return std::make_unique<TtlCache<K, V>>(
            capacity, ttl, std::move(clock));
    }

    throw std::invalid_argument("unknown cache policy: " + policy);
}

// Names accepted by make_cache().
inline std::vector<std::string> all_policies() {
    return {"lru", "lfu", "fifo", "lifo", "mru", "random", "ttl"};
}
}
