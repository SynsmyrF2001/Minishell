#define CATCH_CONFIG_MAIN
#include "catch2/catch.hpp"
#include "thread_pool.hpp"

#include <atomic>
#include <chrono>
#include <mutex>
#include <stdexcept>
#include <vector>

TEST_CASE("Submit and retrieve a single result") {
    ThreadPool pool(2);
    auto future = pool.submit([]() { return 42; });
    REQUIRE(future.get() == 42);
    pool.shutdown();
}

TEST_CASE("All submitted tasks complete") {
    ThreadPool pool(4);
    std::atomic<int> counter{0};
    std::vector<std::future<void>> futures;
    futures.reserve(1000);
    for (int i = 0; i < 1000; ++i)
        futures.push_back(pool.submit([&counter]() { counter.fetch_add(1); }));
    for (auto& f : futures)
        f.get();
    REQUIRE(counter.load() == 1000);
    pool.shutdown();
}

TEST_CASE("Tasks execute concurrently") {
    ThreadPool pool(4);
    std::atomic<int> concurrent{0};
    std::atomic<int> max_concurrent{0};
    std::vector<std::future<void>> futures;
    futures.reserve(8);
    for (int i = 0; i < 8; ++i) {
        futures.push_back(pool.submit([&concurrent, &max_concurrent]() {
            int val = concurrent.fetch_add(1) + 1;
            /* CAS loop to record maximum observed concurrency. */
            int current_max = max_concurrent.load();
            while (val > current_max &&
                   !max_concurrent.compare_exchange_weak(current_max, val)) {}
            std::this_thread::sleep_for(std::chrono::milliseconds(10));
            concurrent.fetch_sub(1);
        }));
    }
    for (auto& f : futures)
        f.get();
    REQUIRE(max_concurrent.load() > 1);
    pool.shutdown();
}

TEST_CASE("Shutdown drains remaining tasks") {
    ThreadPool pool(2);
    std::atomic<int> completed{0};
    for (int i = 0; i < 100; ++i) {
        pool.submit([&completed]() {
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
            completed.fetch_add(1);
        });
    }
    pool.shutdown();
    REQUIRE(completed.load() == 100);
}

TEST_CASE("Futures return correct values under concurrent submission") {
    ThreadPool pool(4);
    std::vector<std::future<int>> futures;
    futures.reserve(50);
    for (int i = 0; i < 50; ++i)
        futures.push_back(pool.submit([i]() { return i * i; }));
    for (int i = 0; i < 50; ++i)
        REQUIRE(futures[i].get() == i * i);
    pool.shutdown();
}

/* ---- stress and edge-case tests ------------------------------------------ */

TEST_CASE("Exception in task propagates via future") {
    ThreadPool pool(2);
    auto future = pool.submit([]() -> int {
        throw std::runtime_error("task error");
        return 0;
    });
    REQUIRE_THROWS_AS(future.get(), std::runtime_error);
    pool.shutdown();
}

TEST_CASE("Single-thread pool completes all tasks correctly") {
    ThreadPool pool(1);
    std::atomic<int> counter{0};
    std::vector<std::future<void>> futures;
    futures.reserve(200);
    for (int i = 0; i < 200; ++i)
        futures.push_back(pool.submit([&counter]() { counter.fetch_add(1); }));
    for (auto& f : futures)
        f.get();
    REQUIRE(counter.load() == 200);
    pool.shutdown();
}

TEST_CASE("High-volume submission — 10 000 tasks") {
    ThreadPool pool(4);
    std::atomic<int> counter{0};
    std::vector<std::future<void>> futures;
    futures.reserve(10000);
    for (int i = 0; i < 10000; ++i)
        futures.push_back(pool.submit([&counter]() {
            counter.fetch_add(1, std::memory_order_relaxed);
        }));
    for (auto& f : futures)
        f.get();
    REQUIRE(counter.load() == 10000);
    pool.shutdown();
}

TEST_CASE("Mixed void and value-returning tasks interleaved") {
    ThreadPool pool(4);
    std::atomic<int> side_effects{0};
    std::vector<std::future<int>>  value_futures;
    std::vector<std::future<void>> void_futures;
    value_futures.reserve(50);
    void_futures.reserve(50);
    for (int i = 0; i < 50; ++i) {
        value_futures.push_back(pool.submit([i]()     { return i * 3; }));
        void_futures.push_back( pool.submit([&side_effects]() {
            side_effects.fetch_add(1);
        }));
    }
    for (int i = 0; i < 50; ++i)
        REQUIRE(value_futures[i].get() == i * 3);
    for (auto& f : void_futures)
        f.get();
    REQUIRE(side_effects.load() == 50);
    pool.shutdown();
}

TEST_CASE("Work stealing under uneven load") {
    /* 8 workers, 200 tasks each sleeping briefly — forces steal activity. */
    ThreadPool pool(8);
    std::atomic<int> counter{0};
    std::vector<std::future<void>> futures;
    futures.reserve(200);
    for (int i = 0; i < 200; ++i)
        futures.push_back(pool.submit([&counter]() {
            std::this_thread::sleep_for(std::chrono::microseconds(200));
            counter.fetch_add(1, std::memory_order_relaxed);
        }));
    for (auto& f : futures)
        f.get();
    REQUIRE(counter.load() == 200);
    pool.shutdown();
}

TEST_CASE("Repeated pool create and destroy — 5 cycles") {
    for (int cycle = 0; cycle < 5; ++cycle) {
        ThreadPool pool(4);
        std::atomic<int> counter{0};
        std::vector<std::future<void>> futures;
        futures.reserve(100);
        for (int i = 0; i < 100; ++i)
            futures.push_back(pool.submit([&counter]() {
                counter.fetch_add(1, std::memory_order_relaxed);
            }));
        for (auto& f : futures)
            f.get();
        REQUIRE(counter.load() == 100);
        pool.shutdown();
    }
}

TEST_CASE("Future result chaining across tasks") {
    ThreadPool pool(4);
    auto f1 = pool.submit([]() { return 7; });
    int val = f1.get();
    auto f2 = pool.submit([val]() { return val * val; });
    REQUIRE(f2.get() == 49);
    pool.shutdown();
}

TEST_CASE("Many threads — 16 workers, 2000 tasks") {
    ThreadPool pool(16);
    std::atomic<int> counter{0};
    std::vector<std::future<void>> futures;
    futures.reserve(2000);
    for (int i = 0; i < 2000; ++i)
        futures.push_back(pool.submit([&counter]() {
            counter.fetch_add(1, std::memory_order_relaxed);
        }));
    for (auto& f : futures)
        f.get();
    REQUIRE(counter.load() == 2000);
    pool.shutdown();
}
