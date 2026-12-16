#pragma once

#include "../cache.hpp"

#include <cstddef>
#include <functional>
#include <list>
#include <optional>
#include <unordered_map>
#include <utility>

namespace cachekit {

template <typename Key, typename Value, typename Hash = std::hash<Key>,
          typename KeyEqual = std::equal_to<Key>>
class MruCache : public ICache<Key, Value> {
public:
    explicit MruCache(std::size_t capacity,
                      const Hash& hash = Hash(),
                      const KeyEqual& key_equal = KeyEqual())
        : capacity_(capacity), index_(0, hash, key_equal) {}

    std::optional<Value> get(const Key& key) override {
        typename Index::iterator found = index_.find(key);
        if (found == index_.end()) {
            ++stats_.misses;
            return std::nullopt;
        }
        touch(found->second);
        ++stats_.hits;
        return found->second->second;
    }

    void put(const Key& key, Value value) override {
        typename Index::iterator found = index_.find(key);
        if (found != index_.end()) {
            found->second->second = std::move(value);
            touch(found->second);
            return;
        }
        if (capacity_ == 0) {
            return;
        }

        // Evict the most recently used existing entry before inserting.
        if (entries_.size() >= capacity_) {
            evict_most_recent();
        }
        entries_.emplace_front(key, std::move(value));
        try {
            index_.emplace(entries_.front().first, entries_.begin());
        } catch (...) {
            entries_.pop_front();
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

    void touch(typename Entries::iterator entry) {
        entries_.splice(entries_.begin(), entries_, entry);
    }

    void evict_most_recent() {
        index_.erase(entries_.front().first);
        entries_.pop_front();
        ++stats_.evictions;
    }

    std::size_t capacity_;
    Entries entries_; // Most recently used entry is at the front.
    Index index_;
    Stats stats_;
};

} // namespace cachekit
