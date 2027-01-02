# parasearch

A multi-threaded command-line directory and log search engine built from scratch in modern C++20. Uses a custom RAII producer-consumer `ThreadPool` and recursive filesystem traversal to search large collections of log files across multiple CPU cores.

## Features

- **Custom RAII Thread Pool:** Spawns a fixed pool of worker threads (`std::thread::hardware_concurrency()`) synchronized via `std::mutex` and `std::condition_variable` to avoid thread-creation overhead and busy-waiting.
- **Producer-Consumer Pipelining:** Worker threads begin processing files immediately as the main thread discovers them, rather than waiting for full directory traversal to finish.
- **Recursive Directory Traversal:** Accepts any combination of individual file paths and directory paths using `std::filesystem::recursive_directory_iterator` with safe permission-denied handling.
- **Thread-Safe I/O & Match Aggregation:** Synchronizes console output with `std::lock_guard` to prevent interleaved lines and aggregates match counts lock-free via `std::atomic<size_t>`.
- **Built-in Execution Timer:** Reports total search latency in milliseconds using `std::chrono::steady_clock`.

## Build Instructions

Requires a C++20-compatible compiler (GCC 10+, Clang 10+, or MSVC) with POSIX thread support (`-pthread` on Linux/WSL).

```bash
g++ -O3 -std=c++20 -pthread main.cpp -o parasearch
```

## Usages

```bash
./parasearch <keyword> <path1> [path2 ...]
```

## Examples

```bash
# Search for "ERROR" across multiple specific log files
./parasearch ERROR auth.log db.log api.log

# Recursively search an entire logs directory and a standalone file
./parasearch ERROR ./bench_logs/ system.log

```

## Thread-Scaling Benchmarks

Tested across a multi-file dataset (**25,000,000 total lines / ~2+ GB** across 5 log files, **12,509,595 total matches**):

| Worker Threads                    | Execution Time              | Speedup vs. 1 Thread |
| --------------------------------- | --------------------------- | -------------------- |
| ****1 Thread****                  | 2,174 ms                    | 1.00x (Baseline)     |
| ****2 Threads****                 | 1,522 ms                    | 1.43x                |
| ****4 Threads****                 | 1,195 ms                    | 1.82x                |
| ****8 Threads (Best / Median)**** | **900 ms** (~992 ms median) | **2.42x**            |

### Key Concurrency Takeaways

- **Parallel Scaling & Hardware Limits:** Scaling from 1 to 4 threads cut execution time nearly in half (`2,174 ms` $\rightarrow$ `1,195 ms`). Moving from 4 to 8 threads yielded smaller incremental gains (`~900–992 ms`) as physical CPU cores saturated and SSD/RAM bandwidth became the primary bottleneck (Amdahl's Law).
- **OS Scheduling & Thermal Jitter:** At 8 active threads, run-to-run variance (`900 ms` to `1,220 ms`) reflects OS scheduler preemption, CPU boost/thermal limits under full multi-core load, and SSD I/O queue contention.
