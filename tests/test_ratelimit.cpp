#include <cachekit/ratelimit/sliding_window.hpp>
#include <cachekit/ratelimit/token_bucket.hpp>

#include <chrono>
#include <iostream>
#include <stdexcept>

namespace {

int failures = 0;

#define CHECK(condition) do { \
    if (!(condition)) { \
        std::cerr << __FILE__ << ':' << __LINE__ \
                  << ": check failed: " #condition "\n"; \
        ++failures; \
    } \
} while (false)

template <typename Function>
bool throws_invalid_argument(Function function) {
    try {
        function();
    } catch (const std::invalid_argument&) {
        return true;
    } catch (...) {
        return false;
    }
    return false;
}

void test_token_bucket_burst_and_refill() {
    cachekit::FakeClock clock;
    cachekit::ratelimit::TokenBucket limiter(2, 1.0, clock);

    CHECK(limiter.allow());
    CHECK(limiter.allow());
    CHECK(!limiter.allow()); // Starts with two tokens; the third request is denied.

    clock.advance(std::chrono::milliseconds{500});
    CHECK(!limiter.allow()); // Only half a token has refilled.
    clock.advance(std::chrono::milliseconds{500});
    CHECK(limiter.allow()); // One full token is now available.
    CHECK(!limiter.allow());
}

void test_token_bucket_refill_cap_and_zero_capacity() {
    cachekit::FakeClock clock;
    cachekit::ratelimit::TokenBucket limiter(1, 2.0, clock);
    CHECK(limiter.allow());

    clock.advance(std::chrono::seconds{10});
    CHECK(limiter.allow()); // Refill is capped at the one-token capacity.
    CHECK(!limiter.allow());

    cachekit::ratelimit::TokenBucket zero_capacity(0, 1.0, clock);
    CHECK(!zero_capacity.allow());
}

void test_token_bucket_rejects_invalid_rate() {
    cachekit::FakeClock clock;
    CHECK(throws_invalid_argument([&] {
        cachekit::ratelimit::TokenBucket invalid(2, -1.0, clock);
    }));
}

void test_sliding_window_limit_and_expiration() {
    cachekit::FakeClock clock;
    cachekit::ratelimit::SlidingWindow limiter(
        2, std::chrono::seconds{10}, clock);

    CHECK(limiter.allow());
    CHECK(limiter.allow());
    CHECK(!limiter.allow());

    clock.advance(std::chrono::seconds{9});
    CHECK(!limiter.allow());
    clock.advance(std::chrono::seconds{1});
    CHECK(limiter.allow()); // Requests exactly ten seconds old have expired.
}

void test_sliding_window_zero_limit_and_invalid_window() {
    cachekit::FakeClock clock;
    cachekit::ratelimit::SlidingWindow zero_limit(
        0, std::chrono::seconds{5}, clock);
    CHECK(!zero_limit.allow());

    CHECK(throws_invalid_argument([&] {
        cachekit::ratelimit::SlidingWindow invalid(
            2, cachekit::Duration::zero(), clock);
    }));
}

} // namespace

int main() {
    test_token_bucket_burst_and_refill();
    test_token_bucket_refill_cap_and_zero_capacity();
    test_token_bucket_rejects_invalid_rate();
    test_sliding_window_limit_and_expiration();
    test_sliding_window_zero_limit_and_invalid_window();

    if (failures != 0) {
        std::cerr << failures << " rate limiter checks failed\n";
        return 1;
    }
    std::cout << "All rate limiter checks passed\n";
    return 0;
}
