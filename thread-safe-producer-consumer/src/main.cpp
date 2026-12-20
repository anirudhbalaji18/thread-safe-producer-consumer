#include "bounded_queue.hpp"

#include <atomic>
#include <chrono>
#include <cstdint>
#include <cstdlib>
#include <exception>
#include <iomanip>
#include <iostream>
#include <stdexcept>
#include <string>
#include <thread>
#include <vector>

namespace {

struct Config {
    std::uint64_t tasks{1'000'000};
    unsigned producers{4};
    unsigned consumers{4};
    std::size_t capacity{1024};
};

void print_usage(const char* executable) {
    std::cout << "Usage: " << executable
              << " [--tasks N] [--producers N] [--consumers N] [--capacity N]\n"
              << "Defaults: --tasks 1000000 --producers 4 --consumers 4 --capacity 1024\n";
}

std::uint64_t parse_positive(const std::string& value, const std::string& option) {
    std::size_t parsed = 0;
    const auto number = std::stoull(value, &parsed);
    if (parsed != value.size() || number == 0) {
        throw std::invalid_argument(option + " expects a positive integer");
    }
    return number;
}

Config parse_args(int argc, char** argv) {
    Config config;
    for (int i = 1; i < argc; ++i) {
        const std::string option = argv[i];
        if (option == "--help" || option == "-h") {
            print_usage(argv[0]);
            std::exit(0);
        }
        if (i + 1 >= argc) {
            throw std::invalid_argument("Missing value for " + option);
        }
        const std::string value = argv[++i];
        const auto number = parse_positive(value, option);
        if (option == "--tasks") config.tasks = number;
        else if (option == "--producers") config.producers = static_cast<unsigned>(number);
        else if (option == "--consumers") config.consumers = static_cast<unsigned>(number);
        else if (option == "--capacity") config.capacity = static_cast<std::size_t>(number);
        else throw std::invalid_argument("Unknown option: " + option);
    }
    if (config.producers > 256 || config.consumers > 256) {
        throw std::invalid_argument("Use at most 256 producers and 256 consumers");
    }
    return config;
}

// Small deterministic workload so the benchmark measures queue + dispatch overhead
// without requiring external libraries. This is not a representative application workload.
std::uint64_t process_task(std::uint64_t task_id) {
    std::uint64_t value = task_id + 0x9e3779b97f4a7c15ULL;
    value = (value ^ (value >> 30)) * 0xbf58476d1ce4e5b9ULL;
    value = (value ^ (value >> 27)) * 0x94d049bb133111ebULL;
    return value ^ (value >> 31);
}

} // namespace

int main(int argc, char** argv) {
    try {
        const Config config = parse_args(argc, argv);
        BoundedQueue<std::uint64_t> queue(config.capacity);
        std::atomic<std::uint64_t> next_task{0};
        std::atomic<std::uint64_t> completed{0};
        std::atomic<std::uint64_t> checksum{0};

        std::vector<std::thread> producers;
        std::vector<std::thread> consumers;
        producers.reserve(config.producers);
        consumers.reserve(config.consumers);

        const auto start = std::chrono::steady_clock::now();

        for (unsigned i = 0; i < config.consumers; ++i) {
            consumers.emplace_back([&] {
                std::uint64_t task_id = 0;
                while (queue.pop(task_id)) {
                    checksum.fetch_xor(process_task(task_id), std::memory_order_relaxed);
                    completed.fetch_add(1, std::memory_order_relaxed);
                }
            });
        }

        for (unsigned i = 0; i < config.producers; ++i) {
            producers.emplace_back([&] {
                while (true) {
                    const auto task_id = next_task.fetch_add(1, std::memory_order_relaxed);
                    if (task_id >= config.tasks) break;
                    if (!queue.push(task_id)) break;
                }
            });
        }

        for (auto& producer : producers) producer.join();
        queue.close(); // Consumers finish draining, then pop() returns false.
        for (auto& consumer : consumers) consumer.join();

        const auto stop = std::chrono::steady_clock::now();
        const double seconds = std::chrono::duration<double>(stop - start).count();
        const double throughput = seconds > 0.0 ? completed.load() / seconds : 0.0;

        std::cout << std::fixed << std::setprecision(2)
                  << "Producer-consumer benchmark\n"
                  << "---------------------------\n"
                  << "Tasks requested : " << config.tasks << '\n'
                  << "Tasks completed : " << completed.load() << '\n'
                  << "Producers       : " << config.producers << '\n'
                  << "Consumers       : " << config.consumers << '\n'
                  << "Total worker threads: " << config.producers + config.consumers << '\n'
                  << "Queue capacity  : " << config.capacity << '\n'
                  << "Queue high-water mark: " << queue.high_watermark() << '\n'
                  << "Elapsed time    : " << seconds << " s\n"
                  << "Throughput      : " << throughput << " tasks/s\n"
                  << "Checksum        : " << checksum.load() << '\n';

        if (completed.load() != config.tasks) {
            std::cerr << "ERROR: task count mismatch\n";
            return 2;
        }
        return 0;
    } catch (const std::exception& error) {
        std::cerr << "Error: " << error.what() << '\n';
        return 1;
    }
}
