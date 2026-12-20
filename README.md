# Thread-Safe Producer–Consumer Pipeline

A C++17 concurrency project demonstrating a bounded blocking queue, producer/consumer coordination, backpressure, and graceful shutdown using `std::thread`, `std::mutex`, and `std::condition_variable`.

## Features

- Bounded FIFO queue: memory use is constrained by a configurable capacity.
- Backpressure: producers block while the queue is full instead of growing an unbounded work backlog.
- Blocking consumers: consumers sleep while the queue is empty rather than busy-waiting.
- Graceful shutdown: closing the queue wakes waiters, rejects new submissions, and allows already queued work to drain.
- RAII synchronization: `std::unique_lock` and `std::lock_guard` manage mutex ownership safely.
- Configurable benchmark: producer count, consumer count, task count, and queue capacity.
- Tests for FIFO behavior, close semantics, waiter wake-up, and exactly-once delivery under concurrent load.

## Requirements

- CMake 3.16 or newer
- A C++17 compiler (GCC 9+, Clang 10+, or a recent MSVC)
- A platform with standard C++ thread support

## Build

```bash
git clone https://github.com/<your-username>/thread-safe-producer-consumer.git
cd thread-safe-producer-consumer
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
```

## Run the benchmark

```bash
./build/pipeline
```

On Windows with a Visual Studio CMake generator, the executable is typically under `build/Release/pipeline.exe`.

Example configuration (8 worker threads total):

```bash
./build/pipeline --tasks 1000000 --producers 4 --consumers 4 --capacity 1024
```

Available options:

| Option | Default | Meaning |
|---|---:|---|
| `--tasks` | 1,000,000 | Total number of tasks to generate |
| `--producers` | 4 | Number of producer threads |
| `--consumers` | 4 | Number of consumer threads |
| `--capacity` | 1,024 | Maximum number of queued tasks |

The program reports elapsed time, completed task count, throughput, queue high-water mark, and a checksum. The checksum and task count help verify that work was processed. The included task body is deliberately lightweight, so measured throughput is a microbenchmark result and will vary with CPU, compiler, build mode, and thread configuration.

## Run tests

```bash
ctest --test-dir build --output-on-failure
```

Or run the test executable directly:

```bash
./build/queue_tests
```

## Design overview

The queue owns one mutex and two condition variables:

- `not_full_` coordinates producers waiting for available capacity.
- `not_empty_` coordinates consumers waiting for available work.

Every condition-variable wait uses a predicate, so spurious wake-ups are handled correctly. The queue lock protects all shared queue state. Notifications are issued after releasing the lock where practical, keeping the critical section short.

See [`docs/architecture.md`](docs/architecture.md) for invariants and the shutdown sequence.

## Benchmarking responsibly

For a meaningful throughput claim, build in Release mode, run multiple trials, record CPU/OS/compiler details, and report the median or distribution. Compare different producer/consumer counts and queue capacities. Do not treat the default benchmark's result as a universal performance guarantee.

## Scope

This repository is a clean reconstruction based on the project description in the author's resume. It implements the described concurrency concepts, but it is not evidence that a historical copy of the original source has been recovered. Re-run the benchmark on the target machine before publishing any numerical performance claim.
