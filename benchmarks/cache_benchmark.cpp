#include <cachekit/factory.hpp>

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <iomanip>
#include <iostream>
#include <random>
#include <stdexcept>
#include <string>
#include <vector>

namespace {

struct Operation {
    bool lookup;
    int key;
    int value;
};

std::size_t parse_operation_count(int argc, char** argv) {
    const std::size_t default_count = 500000;
    if (argc < 2) {
        return default_count;
    }

    try {
        const std::size_t count = static_cast<std::size_t>(std::stoull(argv[1]));
        if (count == 0) {
            throw std::invalid_argument("operation count must be greater than zero");
        }
        return count;
    } catch (const std::exception& error) {
        std::cerr << "Invalid operation count: " << error.what() << '\n';
        std::exit(2);
    }
}

void benchmark_policy(const std::string& policy,
                      const std::vector<Operation>& operations,
                      std::size_t capacity) {
    const auto ttl = std::chrono::duration_cast<cachekit::Duration>(
        std::chrono::hours{1});
    auto cache = cachekit::make_cache<int, int>(
        policy, capacity, 12345, ttl);

    for (std::size_t key = 0; key < capacity; ++key) {
        cache->put(static_cast<int>(key), static_cast<int>(key));
    }

    std::uint64_t checksum = 0;
    const auto start = std::chrono::steady_clock::now();
    for (const Operation& operation : operations) {
        if (operation.lookup) {
            const auto value = cache->get(operation.key);
            if (value) {
                checksum += static_cast<std::uint32_t>(*value);
            }
        } else {
            cache->put(operation.key, operation.value);
        }
    }
    const auto elapsed = std::chrono::steady_clock::now() - start;

    const double nanoseconds_per_operation =
        std::chrono::duration<double, std::nano>(elapsed).count() /
        static_cast<double>(operations.size());
    const double million_operations_per_second =
        1000.0 / nanoseconds_per_operation;
    const cachekit::Stats stats = cache->stats();

    std::cout << std::left << std::setw(8) << policy
              << std::right << std::setw(12) << std::fixed << std::setprecision(1)
              << nanoseconds_per_operation
              << std::setw(13) << std::setprecision(2)
              << million_operations_per_second
              << std::setw(12) << std::setprecision(3) << stats.hit_rate()
              << std::setw(13) << stats.evictions
              << "  checksum=" << checksum << '\n';
}

} // namespace

int main(int argc, char** argv) {
    const std::size_t operation_count = parse_operation_count(argc, argv);
    const std::size_t capacity = 4096;
    const std::size_t key_space = capacity * 4;

    // Generate one workload ahead of timing so every policy sees the same
    // operations and random-number generation is excluded from the measurement.
    std::mt19937 generator(8675309);
    std::uniform_int_distribution<std::size_t> key_distribution(0, key_space - 1);
    std::uniform_int_distribution<int> kind_distribution(0, 99);
    std::vector<Operation> operations;
    operations.reserve(operation_count);
    for (std::size_t i = 0; i < operation_count; ++i) {
        operations.push_back(Operation{
            kind_distribution(generator) < 75,
            static_cast<int>(key_distribution(generator)),
            static_cast<int>(i % 1000000)
        });
    }

    std::cout << "CacheKit microbenchmark: " << operation_count
              << " operations, capacity " << capacity
              << " (75% lookups, 25% writes)\n";
    std::cout << std::left << std::setw(8) << "policy"
              << std::right << std::setw(12) << "ns/op"
              << std::setw(13) << "Mops/s"
              << std::setw(12) << "hit rate"
              << std::setw(13) << "evictions"
              << "  checksum\n";

    for (const std::string& policy : cachekit::all_policies()) {
        benchmark_policy(policy, operations, capacity);
    }
}

