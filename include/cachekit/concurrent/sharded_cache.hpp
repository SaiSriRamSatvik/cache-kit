#pragma once

#include "../cache.hpp"

#include <cstddef>
#include <functional>
#include <memory>
#include <mutex>
#include <stdexcept>
#include <utility>
#include <vector>

namespace cachekit {
namespace concurrent {

// Splits a cache into independently locked pieces selected by key hash.
template <typename K, typename V>
class ShardedCache final : public ICache<K, V> {
public:
    using ShardFactory =
        std::function<std::unique_ptr<ICache<K, V>>(std::size_t capacity)>;

    ShardedCache(std::size_t shard_count,
                 std::size_t total_capacity,
                 ShardFactory make_shard)
        : total_capacity_(total_capacity) {
        if (shard_count == 0) {
            throw std::invalid_argument("ShardedCache needs at least one shard");
        }
        if (!make_shard) {
            throw std::invalid_argument("ShardedCache needs a shard factory");
        }
        if (total_capacity > 0 && shard_count > total_capacity) {
            throw std::invalid_argument(
                "shard count cannot exceed capacity");
        }

        shards_.reserve(shard_count);
        const std::size_t base_capacity = total_capacity / shard_count;
        const std::size_t extra_slots = total_capacity % shard_count;

        for (std::size_t i = 0; i < shard_count; ++i) {
            const std::size_t shard_capacity =
                base_capacity + (i < extra_slots ? 1 : 0);
            auto shard = std::make_unique<Shard>();
            shard->cache = make_shard(shard_capacity);
            if (!shard->cache) {
                throw std::invalid_argument("shard factory returned a null cache");
            }
            shards_.push_back(std::move(shard));
        }
    }

    std::optional<V> get(const K& key) override {
        Shard& shard = shard_for(key);
        std::lock_guard<std::mutex> lock(shard.mutex);
        return shard.cache->get(key);
    }

    void put(const K& key, V value) override {
        Shard& shard = shard_for(key);
        std::lock_guard<std::mutex> lock(shard.mutex);
        shard.cache->put(key, std::move(value));
    }

    std::size_t size() const override {
        std::size_t total = 0;
        for (const auto& shard_ptr : shards_) {
            Shard& shard = *shard_ptr;
            std::lock_guard<std::mutex> lock(shard.mutex);
            total += shard.cache->size();
        }
        return total;
    }

    std::size_t capacity() const override {
        return total_capacity_;
    }

    Stats stats() const override {
        Stats total;
        for (const auto& shard_ptr : shards_) {
            Shard& shard = *shard_ptr;
            std::lock_guard<std::mutex> lock(shard.mutex);
            total += shard.cache->stats();
        }
        return total;
    }

    void clear() override {
        for (const auto& shard_ptr : shards_) {
            Shard& shard = *shard_ptr;
            std::lock_guard<std::mutex> lock(shard.mutex);
            shard.cache->clear();
        }
    }

private:
    struct Shard {
        std::unique_ptr<ICache<K, V>> cache;
        mutable std::mutex mutex;
    };

    Shard& shard_for(const K& key) const {
        const std::size_t index = hasher_(key) % shards_.size();
        return *shards_[index];
    }

    std::vector<std::unique_ptr<Shard>> shards_;
    std::hash<K> hasher_;
    std::size_t total_capacity_;
};
}
}
