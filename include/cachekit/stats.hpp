#pragma once

#include <cstddef>

namespace cachekit {

struct Stats {
    std::size_t hits = 0;
    std::size_t misses = 0;
    std::size_t evictions = 0;

    double hit_rate() const {
        const std::size_t lookups = hits + misses;
        return lookups == 0
            ? 0.0
            : static_cast<double>(hits) / static_cast<double>(lookups);
    }

    Stats& operator+=(const Stats& other) {
        hits += other.hits;
        misses += other.misses;
        evictions += other.evictions;
        return *this;
    }
};

} // namespace cachekit
