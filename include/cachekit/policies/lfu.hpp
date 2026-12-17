#pragma once

#include "../cache.hpp"

#include <cstddef>
#include <functional>
#include <optional>
#include <unordered_map>
#include <utility>

namespace cachekit {

template <typename Key, typename Value, typename Hash = std::hash<Key>,
          typename KeyEqual = std::equal_to<Key>>
class LfuCache : public ICache<Key, Value> {
public:
    explicit LfuCache(std::size_t capacity,
                      const Hash& hash = Hash(),
                      const KeyEqual& key_equal = KeyEqual())
        : capacity_(capacity), entries_(0, hash, key_equal), sequence_(0) {}

    std::optional<Value> get(const Key& key) override {
        typename Index::iterator found = entries_.find(key);
        if (found == entries_.end()) {
            ++stats_.misses;
            return std::nullopt;
        }
        ++found->second.frequency;
        found->second.last_used = next_sequence();
        ++stats_.hits;
        return found->second.value;
    }

    void put(const Key& key, Value value) override {
        typename Index::iterator found = entries_.find(key);
        if (found != entries_.end()) {
            found->second.value = std::move(value);
            ++found->second.frequency;
            found->second.last_used = next_sequence();
            return;
        }
        if (capacity_ == 0) {
            return;
        }

        typename Index::iterator inserted =
            entries_.emplace(key, Entry(std::move(value), 1, next_sequence())).first;
        if (entries_.size() > capacity_) {
            // The new item must be admitted even when it starts with frequency 1.
            evict_least_frequent(inserted);
        }
    }

    std::size_t size() const override { return entries_.size(); }
    std::size_t capacity() const override { return capacity_; }
    Stats stats() const override { return stats_; }

    void clear() override { entries_.clear(); }

private:
    struct Entry {
        Entry(Value value_in, std::size_t frequency_in, std::size_t last_used_in)
            : value(std::move(value_in)), frequency(frequency_in),
              last_used(last_used_in) {}

        Value value;
        std::size_t frequency;
        std::size_t last_used;
    };

    using Index = std::unordered_map<Key, Entry, Hash, KeyEqual>;

    std::size_t next_sequence() {
        // Keep ordering stable even if the counter eventually wraps.
        if (sequence_ == static_cast<std::size_t>(-1)) {
            sequence_ = 0;
            for (auto& item : entries_) {
                item.second.last_used = ++sequence_;
            }
        }
        return ++sequence_;
    }

    void evict_least_frequent(typename Index::iterator protected_entry) {
        typename Index::iterator victim = entries_.begin();
        if (victim == protected_entry) {
            ++victim;
        }
        for (typename Index::iterator it = entries_.begin(); it != entries_.end(); ++it) {
            if (it == protected_entry) {
                continue;
            }
            if (it->second.frequency < victim->second.frequency ||
                (it->second.frequency == victim->second.frequency &&
                 it->second.last_used < victim->second.last_used)) {
                victim = it;
            }
        }
        entries_.erase(victim);
        ++stats_.evictions;
    }

    std::size_t capacity_;
    Index entries_;
    std::size_t sequence_;
    Stats stats_;
};

} // namespace cachekit
