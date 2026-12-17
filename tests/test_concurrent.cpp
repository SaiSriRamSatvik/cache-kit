#include <cachekit/concurrent/locked_cache.hpp>
#include <cachekit/concurrent/sharded_cache.hpp>
#include <cachekit/policies/lru.hpp>

#include <atomic>
#include <cstddef>
#include <iostream>
#include <memory>
#include <thread>
#include <vector>

namespace {

int failures = 0;

#define CHECK(condition) do { \
    if (!(condition)) { \
        std::cerr << __FILE__ << ':' << __LINE__ \
                  << ": check failed: " #condition "\n"; \
        ++failures; \
    } \
} while (false)

template <typename Cache>
void stress_cache(Cache& cache, std::size_t thread_count,
                  std::size_t keys_per_thread, std::size_t iterations) {
    std::atomic<bool> values_are_correct(true);
    std::vector<std::thread> workers;
    workers.reserve(thread_count);

    for (std::size_t worker = 0; worker < thread_count; ++worker) {
        workers.emplace_back([&, worker] {
            const std::size_t first_key = worker * keys_per_thread;
            for (std::size_t i = 0; i < iterations; ++i) {
                const int key = static_cast<int>(first_key + (i % keys_per_thread));
                const int value = key * 10;
                cache.put(key, value);
                const auto result = cache.get(key);
                if (!result || *result != value) {
                    values_are_correct.store(false, std::memory_order_relaxed);
                }
            }
        });
    }

    for (std::thread& worker : workers) {
        worker.join();
    }

    CHECK(values_are_correct.load());
    CHECK(cache.size() == thread_count * keys_per_thread);
    CHECK(cache.capacity() >= cache.size());

    const cachekit::Stats stats = cache.stats();
    CHECK(stats.hits == thread_count * iterations);
    CHECK(stats.misses == 0);
    CHECK(stats.evictions == 0);

    cache.clear();
    CHECK(cache.size() == 0);
}

void test_locked_cache_under_concurrent_access() {
    auto inner = std::make_unique<cachekit::LruCache<int, int>>(256);
    cachekit::concurrent::LockedCache<int, int> cache(std::move(inner));
    stress_cache(cache, 4, 32, 5000);
}

void test_sharded_cache_under_concurrent_access() {
    using Cache = cachekit::concurrent::ShardedCache<int, int>;
    Cache cache(4, 256, [](std::size_t shard_capacity) {
        return std::unique_ptr<cachekit::ICache<int, int>>(
            new cachekit::LruCache<int, int>(shard_capacity));
    });
    stress_cache(cache, 4, 32, 5000);
}

}

int main() {
    test_locked_cache_under_concurrent_access();
    test_sharded_cache_under_concurrent_access();

    if (failures != 0) {
        std::cerr << failures << " concurrent cache check(s) failed\n";
        return 1;
    }
    std::cout << "All concurrent cache checks passed\n";
    return 0;
}
