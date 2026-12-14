#pragma once

#include <chrono>

namespace cachekit {
using Clock = std::chrono::steady_clock;
using TimePoint = Clock::time_point;
using Duration = Clock::duration;
// Interface for anything that can provide the current time.
class IClock {
public:
    virtual ~IClock() = default;
    virtual TimePoint now() const = 0;
};
// Real clock for normal program use.
class SystemClock final : public IClock {
public:
    TimePoint now() const override {
        return Clock::now();
    }
};
// Controllable clock for deterministic tests.
class FakeClock final : public IClock {
public:
    explicit FakeClock(TimePoint start = TimePoint{}) : current_time_(start) {}
    TimePoint now() const override {
        return current_time_;
    }
    void advance(Duration amount) {
        current_time_ += amount;
    }
private:
    TimePoint current_time_;
};
}