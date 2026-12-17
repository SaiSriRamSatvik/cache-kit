#include <cachekit/clock.hpp>
#include <cachekit/policies/fifo.hpp>
#include <cachekit/policies/lfu.hpp>
#include <cachekit/policies/lifo.hpp>
#include <cachekit/policies/lru.hpp>
#include <cachekit/policies/mru.hpp>
#include <cachekit/policies/random.hpp>
#include <cachekit/policies/ttl.hpp>

#include <algorithm>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <memory>
#include <optional>
#include <random>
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

enum class Policy { Lru, Lfu, Fifo, Lifo, Mru, Random };

struct ReferenceEntry {
    int key;
    int value;
    std::size_t frequency;
    std::uint64_t inserted;
    std::uint64_t last_used;
};

// Deliberately simple vector-based cache used as the expected-results oracle.
class ReferenceCache {
public:
    ReferenceCache(std::size_t capacity, Policy policy, std::uint32_t seed)
        : capacity_(capacity), policy_(policy), random_(seed) {}

    std::optional<int> get(int key) {
        auto found = find(key);
        if (found == entries_.end()) {
            ++stats_.misses;
            return std::nullopt;
        }

        ++stats_.hits;
        if (policy_ == Policy::Lru || policy_ == Policy::Mru) {
            found->last_used = next_order();
        } else if (policy_ == Policy::Lfu) {
            ++found->frequency;
            found->last_used = next_order();
        }
        return found->value;
    }

    void put(int key, int value) {
        auto found = find(key);
        if (found != entries_.end()) {
            found->value = value;
            if (policy_ == Policy::Lru || policy_ == Policy::Mru) {
                found->last_used = next_order();
            } else if (policy_ == Policy::Lfu) {
                ++found->frequency;
                found->last_used = next_order();
            }
            return;
        }
        if (capacity_ == 0) {
            return;
        }
        if (entries_.size() >= capacity_) {
            evict_one();
        }

        const std::uint64_t order = next_order();
        entries_.push_back(ReferenceEntry{key, value, 1, order, order});
    }

    void clear() { entries_.clear(); }
    std::size_t size() const { return entries_.size(); }
    cachekit::Stats stats() const { return stats_; }

private:
    using Iterator = std::vector<ReferenceEntry>::iterator;

    Iterator find(int key) {
        return std::find_if(entries_.begin(), entries_.end(), [key](const ReferenceEntry& entry) {
            return entry.key == key;
        });
    }

    std::uint64_t next_order() { return ++order_; }

    void evict_one() {
        Iterator victim = entries_.begin();
        if (policy_ == Policy::Lru) {
            victim = std::min_element(entries_.begin(), entries_.end(),
                [](const ReferenceEntry& a, const ReferenceEntry& b) {
                    return a.last_used < b.last_used;
                });
        } else if (policy_ == Policy::Mru) {
            victim = std::max_element(entries_.begin(), entries_.end(),
                [](const ReferenceEntry& a, const ReferenceEntry& b) {
                    return a.last_used < b.last_used;
                });
        } else if (policy_ == Policy::Lfu) {
            victim = std::min_element(entries_.begin(), entries_.end(),
                [](const ReferenceEntry& a, const ReferenceEntry& b) {
                    if (a.frequency != b.frequency) {
                        return a.frequency < b.frequency;
                    }
                    return a.last_used < b.last_used;
                });
        } else if (policy_ == Policy::Fifo) {
            victim = std::min_element(entries_.begin(), entries_.end(),
                [](const ReferenceEntry& a, const ReferenceEntry& b) {
                    return a.inserted < b.inserted;
                });
        } else if (policy_ == Policy::Lifo) {
            victim = std::max_element(entries_.begin(), entries_.end(),
                [](const ReferenceEntry& a, const ReferenceEntry& b) {
                    return a.inserted < b.inserted;
                });
        } else {
            std::uniform_int_distribution<std::size_t> choose(0, entries_.size() - 1);
            victim = entries_.begin() + static_cast<std::ptrdiff_t>(choose(random_));
        }

        entries_.erase(victim);
        ++stats_.evictions;
    }

    std::size_t capacity_;
    Policy policy_;
    std::vector<ReferenceEntry> entries_;
    std::uint64_t order_ = 0;
    std::mt19937 random_;
    cachekit::Stats stats_;
};

template <typename Cache>
void compare_policy(Cache& actual, Policy policy, std::uint32_t seed,
                    const char* policy_name) {
    constexpr std::size_t capacity = 4;
    ReferenceCache reference(capacity, policy, seed);
    std::mt19937 operations(seed + 100);
    std::uniform_int_distribution<int> key_distribution(0, 9);
    std::uniform_int_distribution<int> value_distribution(-1000, 1000);
    std::uniform_int_distribution<int> operation_distribution(0, 99);

    for (int step = 0; step < 3000; ++step) {
        const int key = key_distribution(operations);
        const int operation = operation_distribution(operations);
        if (operation < 50) {
            const auto actual_value = actual.get(key);
            const auto expected_value = reference.get(key);
            if (actual_value != expected_value) {
                std::cerr << policy_name << " result mismatch at operation " << step << '\n';
                ++failures;
                return;
            }
        } else if (operation < 97) {
            const int value = value_distribution(operations);
            actual.put(key, value);
            reference.put(key, value);
        } else {
            actual.clear();
            reference.clear();
        }

        if (actual.size() != reference.size()) {
            std::cerr << policy_name << " size mismatch at operation " << step << '\n';
            ++failures;
            return;
        }
        const cachekit::Stats actual_stats = actual.stats();
        const cachekit::Stats expected_stats = reference.stats();
        if (actual_stats.hits != expected_stats.hits ||
            actual_stats.misses != expected_stats.misses ||
            actual_stats.evictions != expected_stats.evictions) {
            std::cerr << policy_name << " stats mismatch at operation " << step
                      << " (actual hits/misses/evictions: " << actual_stats.hits << '/'
                      << actual_stats.misses << '/' << actual_stats.evictions
                      << "; expected: " << expected_stats.hits << '/'
                      << expected_stats.misses << '/' << expected_stats.evictions << ")\n";
            ++failures;
            return;
        }
    }
}

void test_eviction_policies_against_reference() {
    constexpr std::uint32_t seed = 71239;
    cachekit::LruCache<int, int> lru(4);
    cachekit::LfuCache<int, int> lfu(4);
    cachekit::FifoCache<int, int> fifo(4);
    cachekit::LifoCache<int, int> lifo(4);
    cachekit::MruCache<int, int> mru(4);
    cachekit::RandomCache<int, int> random(4, seed);

    compare_policy(lru, Policy::Lru, seed, "LRU");
    compare_policy(lfu, Policy::Lfu, seed, "LFU");
    compare_policy(fifo, Policy::Fifo, seed, "FIFO");
    compare_policy(lifo, Policy::Lifo, seed, "LIFO");
    compare_policy(mru, Policy::Mru, seed, "MRU");
    compare_policy(random, Policy::Random, seed, "Random");
}

struct TtlReferenceEntry {
    int key;
    int value;
    cachekit::TimePoint expires_at;
};

class TtlReferenceCache {
public:
    TtlReferenceCache(std::size_t capacity, cachekit::Duration ttl,
                      const cachekit::IClock& clock)
        : capacity_(capacity), ttl_(ttl), clock_(clock) {}

    std::optional<int> get(int key) {
        purge_expired();
        auto found = find(key);
        if (found == entries_.end()) {
            ++stats_.misses;
            return std::nullopt;
        }
        ++stats_.hits;
        return found->value;
    }

    void put(int key, int value) {
        purge_expired();
        if (capacity_ == 0 || ttl_ <= cachekit::Duration::zero()) {
            return;
        }
        auto found = find(key);
        if (found != entries_.end()) {
            found->value = value;
            found->expires_at = clock_.now() + ttl_;
            return;
        }
        if (entries_.size() >= capacity_) {
            auto victim = std::min_element(entries_.begin(), entries_.end(),
                [](const TtlReferenceEntry& a, const TtlReferenceEntry& b) {
                    return a.expires_at < b.expires_at;
                });
            entries_.erase(victim);
            ++stats_.evictions;
        }
        entries_.push_back(TtlReferenceEntry{key, value, clock_.now() + ttl_});
    }

    void clear() { entries_.clear(); }

    std::size_t size() const {
        std::size_t live = 0;
        for (const auto& entry : entries_) {
            if (entry.expires_at > clock_.now()) {
                ++live;
            }
        }
        return live;
    }

    cachekit::Stats stats() const { return stats_; }

private:
    using Iterator = std::vector<TtlReferenceEntry>::iterator;

    Iterator find(int key) {
        return std::find_if(entries_.begin(), entries_.end(), [key](const TtlReferenceEntry& entry) {
            return entry.key == key;
        });
    }

    void purge_expired() {
        const cachekit::TimePoint now = clock_.now();
        for (auto it = entries_.begin(); it != entries_.end();) {
            if (it->expires_at <= now) {
                it = entries_.erase(it);
                ++stats_.evictions;
            } else {
                ++it;
            }
        }
    }

    std::size_t capacity_;
    cachekit::Duration ttl_;
    const cachekit::IClock& clock_;
    std::vector<TtlReferenceEntry> entries_;
    cachekit::Stats stats_;
};

void test_ttl_against_reference() {
    const cachekit::Duration ttl = std::chrono::seconds{5};
    auto clock = std::make_shared<cachekit::FakeClock>();
    cachekit::TtlCache<int, int> actual(8, ttl, clock);
    TtlReferenceCache reference(8, ttl, *clock);
    std::mt19937 operations(99173);
    std::uniform_int_distribution<int> key_distribution(0, 7);
    std::uniform_int_distribution<int> value_distribution(-500, 500);
    std::uniform_int_distribution<int> operation_distribution(0, 99);
    std::uniform_int_distribution<int> advance_distribution(0, 3);

    for (int step = 0; step < 2000; ++step) {
        const int key = key_distribution(operations);
        const int operation = operation_distribution(operations);
        if (operation < 45) {
            if (actual.get(key) != reference.get(key)) {
                std::cerr << "TTL result mismatch at operation " << step << '\n';
                ++failures;
                return;
            }
        } else if (operation < 85) {
            const int value = value_distribution(operations);
            actual.put(key, value);
            reference.put(key, value);
        } else if (operation < 97) {
            const auto elapsed = std::chrono::seconds{advance_distribution(operations)};
            clock->advance(elapsed);
        } else {
            actual.clear();
            reference.clear();
        }

        if (actual.size() != reference.size()) {
            std::cerr << "TTL size mismatch at operation " << step << '\n';
            ++failures;
            return;
        }
        const cachekit::Stats actual_stats = actual.stats();
        const cachekit::Stats expected_stats = reference.stats();
        if (actual_stats.hits != expected_stats.hits ||
            actual_stats.misses != expected_stats.misses ||
            actual_stats.evictions != expected_stats.evictions) {
            std::cerr << "TTL stats mismatch at operation " << step
                      << " (actual hits/misses/evictions: " << actual_stats.hits << '/'
                      << actual_stats.misses << '/' << actual_stats.evictions
                      << "; expected: " << expected_stats.hits << '/'
                      << expected_stats.misses << '/' << expected_stats.evictions << ")\n";
            ++failures;
            return;
        }
    }
}

}

int main() {
    test_eviction_policies_against_reference();
    test_ttl_against_reference();

    if (failures != 0) {
        std::cerr << failures << " reference comparison(s) failed\n";
        return 1;
    }
    std::cout << "All reference comparisons passed\n";
    return 0;
}
