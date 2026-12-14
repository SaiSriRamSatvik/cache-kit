#pragma once

#include <cstddef>

namespace cachekit {
struct Stats {
    std::size_t hits = 0;
    std::size_t misses = 0;
    std::size_t evictions = 0;
    double hit_rate() const {
        const std::size_t lookups = hits + misses;
        if (lookups == 0) {
            return 0.0;
        }

        return static_cast<double>(hits)/lookups;
    }
    Stats& operator+=(const Stats& other) {
        hits += other.hits;
        misses += other.misses;
        evictions += other.evictions;
        return *this;
    }
};
} 