#pragma once

#include "../stats.hpp"

#include <cstddef>
#include <functional>
#include <list>
#include <unordered_map>
#include <utility>

namespace cachekit {

// A fixed-capacity cache that evicts the least recently used entry first.
// Pointers returned by get() or peek() stay valid until the entry is erased
// or evicted.
template <typename Key, typename Value, typename Hash = std::hash<Key>,
          typename KeyEqual = std::equal_to<Key>>
class LruCache {
public:
    explicit LruCache(std::size_t capacity,
                      const Hash& hash = Hash(),
                      const KeyEqual& key_equal = KeyEqual())
        : capacity_(capacity), index_(0, hash, key_equal) {}

    Value* get(const Key& key) {
        typename Index::iterator found = index_.find(key);
        if (found == index_.end()) {
            ++stats_.misses;
            return 0;
        }

        touch(found->second);
        ++stats_.hits;
        return &found->second->second;
    }

    const Value* peek(const Key& key) const {
        typename Index::const_iterator found = index_.find(key);
        return found == index_.end() ? 0 : &found->second->second;
    }

    bool contains(const Key& key) const {
        return index_.find(key) != index_.end();
    }

    void put(const Key& key, const Value& value) {
        typename Index::iterator found = index_.find(key);
        if (found != index_.end()) {
            found->second->second = value;
            touch(found->second);
            return;
        }
        if (capacity_ == 0) {
            return;
        }

        entries_.push_front(Entry(key, value));
        try {
            index_.insert(std::make_pair(entries_.front().first, entries_.begin()));
        } catch (...) {
            entries_.pop_front();
            throw;
        }
        evict_if_needed();
    }

    void put(Key&& key, Value&& value) {
        typename Index::iterator found = index_.find(key);
        if (found != index_.end()) {
            found->second->second = std::move(value);
            touch(found->second);
            return;
        }
        if (capacity_ == 0) {
            return;
        }

        entries_.push_front(Entry(std::move(key), std::move(value)));
        try {
            index_.insert(std::make_pair(entries_.front().first, entries_.begin()));
        } catch (...) {
            entries_.pop_front();
            throw;
        }
        evict_if_needed();
    }

    bool erase(const Key& key) {
        typename Index::iterator found = index_.find(key);
        if (found == index_.end()) {
            return false;
        }
        entries_.erase(found->second);
        index_.erase(found);
        return true;
    }

    void clear() {
        index_.clear();
        entries_.clear();
    }

    void reset_stats() { stats_ = Stats(); }

    std::size_t size() const { return entries_.size(); }
    std::size_t capacity() const { return capacity_; }
    bool empty() const { return entries_.empty(); }

    const Stats& stats() const { return stats_; }

private:
    typedef std::pair<Key, Value> Entry;
    typedef std::list<Entry> Entries;
    typedef typename Entries::iterator EntryIterator;
    typedef std::unordered_map<Key, EntryIterator, Hash, KeyEqual> Index;

    void touch(EntryIterator entry) {
        entries_.splice(entries_.begin(), entries_, entry);
    }

    void evict_if_needed() {
        if (entries_.size() <= capacity_) {
            return;
        }
        typename Entries::iterator least_recent = --entries_.end();
        index_.erase(least_recent->first);
        entries_.erase(least_recent);
        ++stats_.evictions;
    }

    std::size_t capacity_;
    Entries entries_; // Most recently used entry is at the front.
    Index index_;
    Stats stats_;
};

template <typename Key, typename Value, typename Hash = std::hash<Key>,
          typename KeyEqual = std::equal_to<Key>>
using LRUCache = LruCache<Key, Value, Hash, KeyEqual>;

} // namespace cachekit
