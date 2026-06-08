#define CATCH_CONFIG_MAIN
#include "catch2/catch.hpp"
#include "thread_pool.hpp"

#include <atomic>
#include <chrono>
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
