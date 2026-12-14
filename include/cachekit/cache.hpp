#pragma once

#include "stats.hpp"
#include <cstddef>
#include <optional>

namespace cachekit {
template <typename K, typename V>
class ICache {
public:
    virtual ~ICache() = default;
    virtual std::optional<V> get(const K& key) = 0;
    virtual void put(const K& key, V value) = 0;
    virtual std::size_t size() const = 0;
    virtual std::size_t capacity() const = 0;
    virtual Stats stats() const = 0;
    virtual void clear() = 0;
};
}