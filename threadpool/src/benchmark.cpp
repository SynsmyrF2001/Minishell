#include "thread_pool.hpp"

#include <atomic>
#include <chrono>
#include <iomanip>
#include <iostream>
#include <vector>

using namespace std::chrono;

/* Run num_tasks tasks on a pool of num_threads workers.
   Each task sleeps for work_us microseconds then increments a counter.
   Returns wall-clock milliseconds for all tasks to complete. */
static double run_bench(size_t num_threads, int num_tasks, int work_us)
{
    ThreadPool pool(num_threads);
    std::atomic<int> counter{0};
    std::vector<std::future<void>> futures;
    futures.reserve(static_cast<size_t>(num_tasks));

    auto t0 = high_resolution_clock::now();

    for (int i = 0; i < num_tasks; ++i) {
        futures.push_back(pool.submit([&counter, work_us]() {
            if (work_us > 0)
                std::this_thread::sleep_for(microseconds(work_us));
            counter.fetch_add(1, std::memory_order_relaxed);
        }));
    }
    for (auto& f : futures)
        f.get();

    double ms = duration_cast<nanoseconds>(high_resolution_clock::now() - t0).count()
                / 1e6;
    pool.shutdown();
    return ms;
}

static void separator(char c = '-', int n = 62) {
    std::cout << std::string(static_cast<size_t>(n), c) << "\n";
}

int main()
{
    unsigned int hw = std::thread::hardware_concurrency();
    std::cout << "Hardware concurrency: " << hw << " logical cores\n\n";

    /* ------------------------------------------------------------------ */
    /* 1. Submit/execute overhead — zero-work tasks across thread counts   */
    /* ------------------------------------------------------------------ */
    constexpr int OVERHEAD_TASKS = 50000;
    std::cout << "[ 1 ] Submit / execute overhead — "
              << OVERHEAD_TASKS << " zero-work tasks\n";
    separator();
    std::cout << std::left
              << std::setw(10) << "Threads"
              << std::setw(16) << "Wall time (ms)"
              << std::setw(18) << "us / task"
              << "Tasks / sec\n";
    separator();
    for (size_t t : {1u, 2u, 4u, 8u, 16u}) {
        double ms  = run_bench(t, OVERHEAD_TASKS, 0);
        double upt = ms * 1000.0 / OVERHEAD_TASKS;
        double tps = OVERHEAD_TASKS / (ms / 1000.0);
        std::cout << std::left
                  << std::setw(10) << t
                  << std::setw(16) << std::fixed << std::setprecision(1) << ms
                  << std::setw(18) << std::fixed << std::setprecision(3) << upt
                  << std::fixed   << std::setprecision(0) << tps << "\n";
    }

    /* ------------------------------------------------------------------ */
    /* 2. Throughput vs task duration — fixed 8 threads, 1000 tasks        */
    /* ------------------------------------------------------------------ */
    constexpr int DUR_TASKS = 1000;
    std::cout << "\n[ 2 ] Throughput vs task duration — 8 threads, "
              << DUR_TASKS << " tasks\n";
    separator();
    std::cout << std::left
              << std::setw(22) << "Task duration (us)"
              << std::setw(16) << "Wall time (ms)"
              << "Tasks / sec\n";
    separator();
    for (int work_us : {0, 10, 100, 500, 1000}) {
        double ms  = run_bench(8, DUR_TASKS, work_us);
        double tps = DUR_TASKS / (ms / 1000.0);
        std::cout << std::left
                  << std::setw(22) << work_us
                  << std::setw(16) << std::fixed << std::setprecision(1) << ms
                  << std::fixed   << std::setprecision(0) << tps << "\n";
    }

    /* ------------------------------------------------------------------ */
    /* 3. Scalability — fixed total work, varying thread count             */
    /*    16 tasks × 20ms each = 320ms sequential                         */
    /* ------------------------------------------------------------------ */
    constexpr int SCALE_TASKS  = 16;
    constexpr int SCALE_WORK   = 20000; /* 20ms in microseconds */
    std::cout << "\n[ 3 ] Scalability — " << SCALE_TASKS
              << " tasks x 20ms each (sequential baseline = "
              << SCALE_TASKS * (SCALE_WORK / 1000) << "ms)\n";
    separator();
    std::cout << std::left
              << std::setw(10) << "Threads"
              << std::setw(18) << "Wall time (ms)"
              << "Speedup vs 1 thread\n";
    separator();
    double baseline_ms = 0.0;
    for (size_t t : {1u, 2u, 4u, 8u, 16u}) {
        double ms = run_bench(t, SCALE_TASKS, SCALE_WORK);
        if (t == 1) baseline_ms = ms;
        std::cout << std::left
                  << std::setw(10) << t
                  << std::setw(18) << std::fixed << std::setprecision(1) << ms
                  << std::fixed   << std::setprecision(2)
                  << (baseline_ms / ms) << "x\n";
    }

    /* ------------------------------------------------------------------ */
    /* 4. High-volume stress — 100 000 tasks, 4 threads                   */
    /* ------------------------------------------------------------------ */
    constexpr int STRESS_TASKS = 100000;
    std::cout << "\n[ 4 ] High-volume stress — "
              << STRESS_TASKS << " tasks, 4 threads\n";
    separator();
    double ms  = run_bench(4, STRESS_TASKS, 0);
    double tps = STRESS_TASKS / (ms / 1000.0);
    std::cout << "Wall time: " << std::fixed << std::setprecision(1) << ms << " ms\n"
              << "Throughput: " << std::fixed << std::setprecision(0) << tps
              << " tasks/sec\n";

    std::cout << "\nDone.\n";
    return 0;
}
