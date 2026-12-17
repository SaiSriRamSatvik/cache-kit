#include <cachekit/policies/lru.hpp>

#include <iostream>
#include <string>

int main() {
    cachekit::LruCache<std::string, std::string> cache(2);

    cache.put("user:1", "Anish");
    cache.put("user:2", "Mira");

    if (const auto name = cache.get("user:1"); name) {
        std::cout << "user:1 = " << *name << '\n';
    }

    // Reading user:1 makes user:2 the least recently used entry.
    cache.put("user:3", "Dev");
    std::cout << "user:2 is "
              << (cache.get("user:2") ? "cached" : "not cached") << '\n';

    const cachekit::Stats stats = cache.stats();
    std::cout << "hits: " << stats.hits
              << ", misses: " << stats.misses
              << ", evictions: " << stats.evictions << '\n';
}

