#include <cachekit/clock.hpp>
#include <cachekit/ratelimit/sliding_window.hpp>
#include <cachekit/ratelimit/token_bucket.hpp>

#include <chrono>
#include <iostream>

int main() {
    cachekit::FakeClock clock;

    cachekit::ratelimit::TokenBucket token_bucket(2, 1.0, clock);
    std::cout << "Token bucket: "
              << token_bucket.allow() << ' '
              << token_bucket.allow() << ' '
              << token_bucket.allow() << " (third request is denied)\n";
    clock.advance(std::chrono::seconds{1});
    std::cout << "After one second: "
              << token_bucket.allow() << " (one token refilled)\n";

    cachekit::ratelimit::SlidingWindow sliding_window(
        2, std::chrono::seconds{5}, clock);
    std::cout << "Sliding window: "
              << sliding_window.allow() << ' '
              << sliding_window.allow() << ' '
              << sliding_window.allow() << " (third request is denied)\n";
    clock.advance(std::chrono::seconds{5});
    std::cout << "After five seconds: "
              << sliding_window.allow() << " (old requests expired)\n";
}

