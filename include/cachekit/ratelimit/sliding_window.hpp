#pragma once

#include "../clock.hpp"

#include <cstddef>
#include <deque>
#include <stdexcept>

namespace cachekit {
namespace ratelimit {

// Allows at most "limit" requests during any rolling "window" duration.
class SlidingWindow {
public:
    SlidingWindow(std::size_t limit, Duration window, IClock& clock)
        : limit_(limit), window_(window), clock_(clock) {
        if (window_ <= Duration::zero()) {
            throw std::invalid_argument("window duration must be positive");
        }
    }

    bool allow() {
        const TimePoint current_time = clock_.now();
        const TimePoint cutoff = current_time - window_;

        // A request exactly at the cutoff is no longer inside the window.
        while (!accepted_requests_.empty() && accepted_requests_.front() <= cutoff) {
            accepted_requests_.pop_front();
        }
        if (accepted_requests_.size() >= limit_) {
            return false;
        }
        accepted_requests_.push_back(current_time);
        return true;
    }

private:
    std::size_t limit_;
    Duration window_;
    IClock& clock_;
    std::deque<TimePoint> accepted_requests_;
};
}
}
