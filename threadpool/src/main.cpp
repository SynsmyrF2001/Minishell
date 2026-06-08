#include "thread_pool.hpp"

#include <chrono>
#include <iostream>
#include <vector>

int main()
{
    unsigned int hw = std::thread::hardware_concurrency();
    size_t num_threads = hw > 0 ? hw : 4;
    std::cout << "Starting ThreadPool with " << num_threads << " threads.\n\n";

    ThreadPool pool(num_threads);

    /* --- Part 1: 20 compute tasks returning i*i --- */
    std::cout << "Submitting 20 compute tasks (i*i)...\n";
    std::vector<std::future<int>> compute_futures;
    compute_futures.reserve(20);
    for (int i = 0; i < 20; ++i)
        compute_futures.push_back(pool.submit([i]() { return i * i; }));

    /* Collect all futures before calling get() — demonstrates that tasks
       may complete out of submission order. */
    for (int i = 0; i < 20; ++i)
        std::cout << "  " << i << "^2 = " << compute_futures[i].get() << "\n";

    /* --- Part 2: 5 concurrent sleep tasks --- */
    std::cout << "\nSubmitting 5 long-running tasks (100ms sleep)...\n";
    std::vector<std::future<void>> sleep_futures;
    sleep_futures.reserve(5);
    for (int i = 0; i < 5; ++i) {
        sleep_futures.push_back(pool.submit([i]() {
            std::cout << "  [task " << i << "] start\n";
            std::this_thread::sleep_for(std::chrono::milliseconds(100));
            std::cout << "  [task " << i << "] done\n";
        }));
    }
    for (auto& f : sleep_futures)
        f.get();

    pool.shutdown();
    std::cout << "\nAll tasks completed. Pool shut down cleanly.\n";
    return 0;
}
