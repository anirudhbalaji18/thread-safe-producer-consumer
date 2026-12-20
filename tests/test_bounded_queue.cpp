#ifdef NDEBUG
#undef NDEBUG
#endif

#include "bounded_queue.hpp"

#include <atomic>
#include <cassert>
#include <chrono>
#include <iostream>
#include <thread>
#include <vector>

void test_fifo_and_drain_after_close() {
    BoundedQueue<int> queue(3);
    assert(queue.push(10));
    assert(queue.push(20));
    queue.close();

    int value = 0;
    assert(queue.pop(value) && value == 10);
    assert(queue.pop(value) && value == 20);
    assert(!queue.pop(value));
    assert(!queue.push(30));
}

void test_waiting_consumer_wakes_on_close() {
    BoundedQueue<int> queue(1);
    std::atomic<bool> returned{false};
    std::thread consumer([&] {
        int value = 0;
        assert(!queue.pop(value));
        returned.store(true);
    });

    std::this_thread::sleep_for(std::chrono::milliseconds(30));
    queue.close();
    consumer.join();
    assert(returned.load());
}

void test_waiting_producer_wakes_on_close() {
    BoundedQueue<int> queue(1);
    assert(queue.push(1)); // Fill the queue so the next push must wait.
    std::atomic<bool> push_result{true};
    std::thread producer([&] {
        push_result.store(queue.push(2));
    });

    std::this_thread::sleep_for(std::chrono::milliseconds(30));
    queue.close();
    producer.join();
    assert(!push_result.load());
}

void test_concurrent_exactly_once_delivery() {
    constexpr int producer_count = 4;
    constexpr int consumer_count = 4;
    constexpr int items_per_producer = 5000;
    constexpr int total_items = producer_count * items_per_producer;

    BoundedQueue<int> queue(128);
    std::vector<std::atomic<int>> seen(total_items);
    for (auto& count : seen) count.store(0);
    std::atomic<int> consumed{0};
    std::vector<std::thread> consumers;
    std::vector<std::thread> producers;

    for (int i = 0; i < consumer_count; ++i) {
        consumers.emplace_back([&] {
            int value = 0;
            while (queue.pop(value)) {
                assert(value >= 0 && value < total_items);
                seen[value].fetch_add(1);
                consumed.fetch_add(1);
            }
        });
    }

    for (int p = 0; p < producer_count; ++p) {
        producers.emplace_back([&, p] {
            const int begin = p * items_per_producer;
            for (int j = 0; j < items_per_producer; ++j) {
                assert(queue.push(begin + j));
            }
        });
    }

    for (auto& producer : producers) producer.join();
    queue.close();
    for (auto& consumer : consumers) consumer.join();

    assert(consumed.load() == total_items);
    for (const auto& count : seen) assert(count.load() == 1);
    assert(queue.high_watermark() <= queue.capacity());
}

int main() {
    test_fifo_and_drain_after_close();
    test_waiting_consumer_wakes_on_close();
    test_waiting_producer_wakes_on_close();
    test_concurrent_exactly_once_delivery();
    std::cout << "All bounded queue tests passed.\n";
}
