#pragma once

#include "../cache.hpp"

#include <memory>
#include <mutex>
#include <stdexcept>
#include <utility>

namespace cachekit {
namespace concurrent {

// Makes one cache safe for calls from multiple threads by serializing access.
template <typename K, typename V>
class LockedCache final : public ICache<K, V> {
public:
    explicit LockedCache(std::unique_ptr<ICache<K, V>> inner)
        : inner_(std::move(inner)) {
        if (!inner_) {
            throw std::invalid_argument("LockedCache requires an inner cache");
        }
    }

    std::optional<V> get(const K& key) override {
        std::lock_guard<std::mutex> lock(mutex_);
        return inner_->get(key);
    }

    void put(const K& key, V value) override {
        std::lock_guard<std::mutex> lock(mutex_);
        inner_->put(key, std::move(value));
    }

    std::size_t size() const override {
        std::lock_guard<std::mutex> lock(mutex_);
        return inner_->size();
    }

    std::size_t capacity() const override {
        std::lock_guard<std::mutex> lock(mutex_);
        return inner_->capacity();
    }

    Stats stats() const override {
        std::lock_guard<std::mutex> lock(mutex_);
        return inner_->stats();
    }

    void clear() override {
        std::lock_guard<std::mutex> lock(mutex_);
        inner_->clear();
    }

private:
    std::unique_ptr<ICache<K, V>> inner_;
    mutable std::mutex mutex_;
};
}
}
