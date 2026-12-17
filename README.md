# CacheKit

Header-only C++17 library for in-memory caching and rate limiting.

## Features

- Seven cache policies: LRU, LFU, FIFO, LIFO, MRU, random eviction and TTL expiration.
- Named cache factory for selecting policies at runtime.
- Token bucket and sliding-window rate limiters.
- Locked and sharded cache wrappers for concurrent access.
- Cache hit, miss and eviction statistics.
- Injectable clocks for deterministic time-based behavior.

## Requirements

- A C++17-compatible compiler.
- Use `-pthread` with GCC or Clang to build concurrency programs.
- No third-party dependencies.

## Using caches

Choose a policy with the named factory. The available policies are LRU, LFU, FIFO, LIFO, MRU, random eviction and TTL. Each cache accepts a capacity. TTL caches require a positive expiration duration. The factory accepts the lowercase policy names `lru`, `lfu`, `fifo`, `lifo`, `mru`, `random` and `ttl`.

For concurrent access, CacheKit provides two wrappers:

- **LockedCache** serializes operations on one underlying cache with a mutex.
- **ShardedCache** distributes keys across independently locked cache shards; configure the shard count, total capacity and a factory for creating each shard's cache.

Both wrappers implement the same cache interface as the policy caches. Use them when a cache is shared across threads.

## Examples

Build and run the examples from the repository root:

```sh
g++ -std=c++17 -Iinclude examples/basic_cache.cpp -o basic_cache
./basic_cache

g++ -std=c++17 -Iinclude examples/choose_policy.cpp -o choose_policy
./choose_policy lfu

g++ -std=c++17 -Iinclude examples/rate_limiters.cpp -o rate_limiters
./rate_limiters
```

The policy example accepts any name returned by `all_policies()`, such as `lru`, `fifo` or `ttl`.

## Benchmark

The microbenchmark runs the same pre-generated workload against each cache policy. It uses 75% lookups and 25% writes, then reports nanoseconds per operation, approximate throughput, hit rate and evictions. Pass an operation count as an optional argument; the default is 500,000.

```sh
g++ -O2 -std=c++17 -Iinclude benchmarks/cache_benchmark.cpp -o cache_benchmark
./cache_benchmark
./cache_benchmark 2000000
```

Results are useful for comparing policies on the same machine and workload. They are not a substitute for measuring your application's access pattern.

## Run tests

From the repository root, compile and run the test programs with GCC or Clang:

```sh
g++ -std=c++17 -Iinclude tests/test_policies.cpp -o test_policies
./test_policies

g++ -std=c++17 -Iinclude tests/test_ratelimit.cpp -o test_ratelimit
./test_ratelimit

g++ -std=c++17 -pthread -Iinclude tests/test_concurrent.cpp -o test_concurrent
./test_concurrent

g++ -std=c++17 -Iinclude tests/test_vs_reference.cpp -o test_vs_reference
./test_vs_reference
```
