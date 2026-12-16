#pragma once

#include "../cache.hpp"
#include "../clock.hpp"

#include <cstddef>
#include <functional>
#include <memory>
#include <optional>
#include <unordered_map>
#include <utility>

namespace cachekit {

template <typename Key, typename Value, typename Hash = std::hash<Key>,
          typename KeyEqual = std::equal_to<Key>>
class TtlCache : public ICache<Key, Value> {
public:
    TtlCache(std::size_t capacity, Duration ttl,
             std::shared_ptr<const IClock> clock = std::make_shared<SystemClock>(),
             const Hash& hash = Hash(),
             const KeyEqual& key_equal = KeyEqual())
        : capacity_(capacity), ttl_(ttl), clock_(std::move(clock)),
          entries_(0, hash, key_equal) {
        if (!clock_) {
            clock_ = std::make_shared<SystemClock>();
        }
    }

    std::optional<Value> get(const Key& key) override {
        const TimePoint now = clock_->now();
        purge_expired(now);
        typename Index::iterator found = entries_.find(key);
        if (found == entries_.end()) {
            ++stats_.misses;
            return std::nullopt;
        }
        ++stats_.hits;
        return found->second.value;
    }

    void put(const Key& key, Value value) override {
        const TimePoint now = clock_->now();
        purge_expired(now);

        if (capacity_ == 0 || ttl_ <= Duration::zero()) {
            return;
        }

        typename Index::iterator found = entries_.find(key);
        if (found != entries_.end()) {
            found->second.value = std::move(value);
            found->second.expires_at = now + ttl_;
            return;
        }

        if (entries_.size() >= capacity_) {
            evict_earliest_expiring();
        }
        entries_.emplace(key, Entry(std::move(value), now + ttl_));
    }

    std::size_t size() const override {
        const TimePoint now = clock_->now();
        std::size_t live_entries = 0;
        for (typename Index::const_iterator it = entries_.begin();
             it != entries_.end(); ++it) {
            if (it->second.expires_at > now) {
                ++live_entries;
            }
        }
        return live_entries;
    }

    std::size_t capacity() const override { return capacity_; }
    Stats stats() const override { return stats_; }

    void clear() override { entries_.clear(); }

private:
    struct Entry {
        Entry(Value value_in, TimePoint expires_at_in)
            : value(std::move(value_in)), expires_at(expires_at_in) {}

        Value value;
        TimePoint expires_at;
    };

    using Index = std::unordered_map<Key, Entry, Hash, KeyEqual>;

    void purge_expired(TimePoint now) {
        for (typename Index::iterator it = entries_.begin(); it != entries_.end();) {
            if (it->second.expires_at <= now) {
                it = entries_.erase(it);
                ++stats_.evictions;
            } else {
                ++it;
            }
        }
    }

    void evict_earliest_expiring() {
        typename Index::iterator victim = entries_.begin();
        for (typename Index::iterator it = entries_.begin(); it != entries_.end(); ++it) {
            if (it->second.expires_at < victim->second.expires_at) {
                victim = it;
            }
        }
        entries_.erase(victim);
        ++stats_.evictions;
    }

    std::size_t capacity_;
    Duration ttl_;
    std::shared_ptr<const IClock> clock_;
    Index entries_;
    Stats stats_;
};

} // namespace cachekit
