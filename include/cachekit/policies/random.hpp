#pragma once

#include "../cache.hpp"

#include <cstddef>
#include <cstdint>
#include <functional>
#include <iterator>
#include <list>
#include <optional>
#include <random>
#include <unordered_map>
#include <utility>

namespace cachekit {

template <typename Key, typename Value, typename Hash = std::hash<Key>,
          typename KeyEqual = std::equal_to<Key>>
class RandomCache : public ICache<Key, Value> {
public:
    explicit RandomCache(
        std::size_t capacity,
        std::uint32_t seed = std::random_device{}(),
        const Hash& hash = Hash(),
        const KeyEqual& key_equal = KeyEqual())
        : capacity_(capacity), index_(0, hash, key_equal), generator_(seed) {}

    std::optional<Value> get(const Key& key) override {
        typename Index::iterator found = index_.find(key);
        if (found == index_.end()) {
            ++stats_.misses;
            return std::nullopt;
        }
        ++stats_.hits;
        return found->second->second;
    }

    void put(const Key& key, Value value) override {
        typename Index::iterator found = index_.find(key);
        if (found != index_.end()) {
            found->second->second = std::move(value);
            return;
        }
        if (capacity_ == 0) {
            return;
        }

        if (entries_.size() >= capacity_) {
            evict_random();
        }
        entries_.emplace_back(key, std::move(value));
        try {
            index_.emplace(entries_.back().first, --entries_.end());
        } catch (...) {
            entries_.pop_back();
            throw;
        }
    }

    std::size_t size() const override { return entries_.size(); }
    std::size_t capacity() const override { return capacity_; }
    Stats stats() const override { return stats_; }

    void clear() override {
        index_.clear();
        entries_.clear();
    }

private:
    using Entry = std::pair<Key, Value>;
    using Entries = std::list<Entry>;
    using Index = std::unordered_map<Key, typename Entries::iterator, Hash, KeyEqual>;

    void evict_random() {
        std::uniform_int_distribution<std::size_t> choose(0, entries_.size() - 1);
        typename Entries::iterator victim = entries_.begin();
        std::advance(victim, static_cast<typename Entries::difference_type>(choose(generator_)));
        index_.erase(victim->first);
        entries_.erase(victim);
        ++stats_.evictions;
    }

    std::size_t capacity_;
    Entries entries_;
    Index index_;
    std::mt19937 generator_;
    Stats stats_;
};

} // namespace cachekit

