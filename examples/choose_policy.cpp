#include <cachekit/factory.hpp>

#include <chrono>
#include <iostream>
#include <string>

int main(int argc, char** argv) {
    const std::string policy = argc > 1 ? argv[1] : "lru";
    const auto ttl = std::chrono::duration_cast<cachekit::Duration>(
        std::chrono::seconds{30});
    auto cache = cachekit::make_cache<int, std::string>(
        policy, 3, 1234, ttl);

    cache->put(1, "one");
    cache->put(2, "two");
    cache->put(3, "three");
    cache->get(1);
    cache->put(4, "four");

    std::cout << "Policy: " << policy << '\n';
    for (int key = 1; key <= 4; ++key) {
        const auto value = cache->get(key);
        std::cout << key << ": ";
        if (value) {
            std::cout << *value;
        } else {
            std::cout << "(evicted or missing)";
        }
        std::cout << '\n';
    }

    const cachekit::Stats stats = cache->stats();
    std::cout << "hits: " << stats.hits
              << ", misses: " << stats.misses
              << ", evictions: " << stats.evictions << '\n';
}

