#pragma once

#include "../clock.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <stdexcept>

namespace cachekit {
namespace ratelimit {

// Allows short bursts, then replenishes permission at steady rate.
class TokenBucket {
public:
    // Starts full. refill_per_second may be zero but cannot be negative.
    TokenBucket(std::size_t capacity, double refill_per_second, IClock& clock)
        : capacity_(static_cast<double>(capacity)),
          tokens_(static_cast<double>(capacity)),
          refill_per_second_(refill_per_second),
          clock_(clock),
          last_refill_(clock.now()) {
        if (!std::isfinite(refill_per_second_) || refill_per_second_ < 0.0) {
            throw std::invalid_argument("refill rate must be finite and non-negative");
        }
    }

    // Returns true if one token was available and consumed.
    bool allow() {
        refill();
        if (tokens_ < 1.0) {
            return false;
        }
        tokens_ -= 1.0;
        return true;
    }

private:
    void refill() {
        const TimePoint current_time = clock_.now();
        if (current_time <= last_refill_) {
            return;
        }
        const double elapsed_seconds =
            std::chrono::duration<double>(current_time - last_refill_).count();
        tokens_ = std::min(
            capacity_, tokens_ + elapsed_seconds * refill_per_second_);
        last_refill_ = current_time;
    }

    double capacity_;
    double tokens_;
    double refill_per_second_;
    IClock& clock_;
    TimePoint last_refill_;
};
}
}
