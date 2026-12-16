#include <cachekit/policies/fifo.hpp>
#include <cachekit/policies/lfu.hpp>
#include <cachekit/policies/lifo.hpp>
#include <cachekit/policies/lru.hpp>
#include <cachekit/policies/mru.hpp>
#include <cachekit/policies/random.hpp>
#include <cachekit/policies/ttl.hpp>

#include <chrono>
#include <iostream>
#include <memory>
#include <string>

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
bool has_value(Cache& cache, int key, const std::string& expected) {
    const auto result = cache.get(key);
    return result.has_value() && *result == expected;
}

void test_lru() {
    cachekit::LruCache<int, std::string> cache(2);
    cache.put(1, "one");
    cache.put(2, "two");
    CHECK(has_value(cache, 1, "one")); // Key 1 becomes most recently used.
    cache.put(3, "three");

    CHECK(!cache.get(2).has_value()); // Least recently used key was evicted.
    CHECK(has_value(cache, 1, "one"));
    CHECK(has_value(cache, 3, "three"));
    CHECK(cache.stats().evictions == 1);
}

void test_lfu() {
    cachekit::LfuCache<int, std::string> cache(2);
    cache.put(1, "one");
    cache.put(2, "two");
    CHECK(has_value(cache, 1, "one")); // Key 1 now has the higher frequency.
    cache.put(3, "three");

    CHECK(has_value(cache, 1, "one"));
    CHECK(!cache.get(2).has_value()); // Key 2 had the lowest frequency.
    CHECK(has_value(cache, 3, "three"));
    CHECK(cache.stats().evictions == 1);
}

void test_fifo() {
    cachekit::FifoCache<int, std::string> cache(2);
    cache.put(1, "one");
    cache.put(2, "two");
    CHECK(has_value(cache, 2, "two")); // A read does not change insertion order.
    cache.put(3, "three");

    CHECK(!cache.get(1).has_value());
    CHECK(has_value(cache, 2, "two"));
    CHECK(has_value(cache, 3, "three"));
    CHECK(cache.stats().evictions == 1);
}

void test_lifo() {
    cachekit::LifoCache<int, std::string> cache(2);
    cache.put(1, "one");
    cache.put(2, "two");
    cache.put(3, "three");

    CHECK(has_value(cache, 1, "one"));
    CHECK(!cache.get(2).has_value()); // Most recently inserted existing key leaves.
    CHECK(has_value(cache, 3, "three"));
    CHECK(cache.stats().evictions == 1);
}

void test_mru() {
    cachekit::MruCache<int, std::string> cache(2);
    cache.put(1, "one");
    cache.put(2, "two");
    CHECK(has_value(cache, 1, "one")); // Key 1 becomes most recently used.
    cache.put(3, "three");

    CHECK(!cache.get(1).has_value());
    CHECK(has_value(cache, 2, "two"));
    CHECK(has_value(cache, 3, "three"));
    CHECK(cache.stats().evictions == 1);
}

void fill_random_cache(cachekit::RandomCache<int, std::string>& cache) {
    cache.put(1, "one");
    cache.put(2, "two");
    cache.put(3, "three");
    cache.put(4, "four");
}

void test_random() {
    cachekit::RandomCache<int, std::string> first(3, 12345);
    cachekit::RandomCache<int, std::string> second(3, 12345);
    fill_random_cache(first);
    fill_random_cache(second);

    CHECK(first.size() == 3);
    CHECK(second.size() == 3);
    CHECK(first.stats().evictions == 1);
    CHECK(second.stats().evictions == 1);

    // The same seed and operation sequence should make the same eviction choice.
    for (int key = 1; key <= 4; ++key) {
        const auto first_result = first.get(key);
        const auto second_result = second.get(key);
        CHECK(first_result.has_value() == second_result.has_value());
        if (first_result && second_result) {
            CHECK(*first_result == *second_result);
        }
    }
}

void test_ttl() {
    auto clock = std::make_shared<cachekit::FakeClock>();
    cachekit::TtlCache<int, std::string> cache(
        2, std::chrono::seconds{5}, clock);

    cache.put(1, "one");
    CHECK(has_value(cache, 1, "one"));
    clock->advance(std::chrono::seconds{4});
    CHECK(has_value(cache, 1, "one"));
    clock->advance(std::chrono::seconds{1});

    CHECK(!cache.get(1).has_value()); // Expired exactly at five seconds.
    CHECK(cache.size() == 0);
    CHECK(cache.stats().evictions == 1);
}

void test_basic_cache_behavior() {
    cachekit::LruCache<int, std::string> cache(1);
    CHECK(!cache.get(99).has_value());
    cache.put(1, "old");
    cache.put(1, "new"); // Updating a key should not add another entry.
    CHECK(cache.size() == 1);
    CHECK(has_value(cache, 1, "new"));

    cache.clear();
    CHECK(cache.size() == 0);
    CHECK(cache.capacity() == 1);
    CHECK(cache.stats().misses == 1);
}

}

int main() {
    test_lru();
    test_lfu();
    test_fifo();
    test_lifo();
    test_mru();
    test_random();
    test_ttl();
    test_basic_cache_behavior();

    if (failures != 0) {
        std::cerr << failures << " policy checks failed\n";
        return 1;
    }
    std::cout << "All cache policy checks passed\n"; 
    return 0;
}
