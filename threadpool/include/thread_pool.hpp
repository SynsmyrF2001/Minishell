#pragma once

#include <atomic>
#include <condition_variable>
#include <deque>
#include <functional>
#include <future>
#include <mutex>
#include <queue>
#include <thread>
#include <vector>

class ThreadPool {
public:
    explicit ThreadPool(size_t num_threads);
    ~ThreadPool();

    template<typename F, typename... Args>
    auto submit(F&& f, Args&&... args) -> std::future<std::invoke_result_t<F, Args...>>;

    void shutdown();

private:
    std::vector<std::thread>                       workers_;
    std::vector<std::deque<std::function<void()>>> local_queues_;
    std::vector<std::mutex>                        local_mutexes_;

    std::queue<std::function<void()>>              global_queue_;
    std::mutex                                     global_mutex_;
    std::condition_variable                        cv_;

    std::atomic<bool>   stop_{false};
    /* Counts tasks sitting in any queue (local or global).
       Incremented after the task is pushed so the predicate never returns true
       before the task is actually available. Decremented on pop. */
    std::atomic<size_t> queued_{0};
    size_t              num_threads_;

    void worker_loop(size_t thread_id);
    bool try_steal(size_t thief_id, std::function<void()>& task);
};

/* ---------- implementation ------------------------------------------------ */

inline ThreadPool::ThreadPool(size_t num_threads)
    : local_queues_(num_threads),
      local_mutexes_(num_threads),
      num_threads_(num_threads)
{
    workers_.reserve(num_threads);
    for (size_t i = 0; i < num_threads; ++i)
        workers_.emplace_back(&ThreadPool::worker_loop, this, i);
}

inline ThreadPool::~ThreadPool()
{
    if (!stop_.load())
        shutdown();
}

inline void ThreadPool::shutdown()
{
    {
        std::lock_guard<std::mutex> lock(global_mutex_);
        stop_.store(true);
    }
    cv_.notify_all();
    for (auto& w : workers_)
        if (w.joinable())
            w.join();
}

inline bool ThreadPool::try_steal(size_t thief_id, std::function<void()>& task)
{
    for (size_t i = 0; i < num_threads_; ++i) {
        if (i == thief_id) continue;
        std::lock_guard<std::mutex> lock(local_mutexes_[i]);
        if (!local_queues_[i].empty()) {
            task = std::move(local_queues_[i].front()); /* FIFO steal */
            local_queues_[i].pop_front();
            queued_.fetch_sub(1, std::memory_order_relaxed);
            return true;
        }
    }
    return false;
}

inline void ThreadPool::worker_loop(size_t thread_id)
{
    while (true) {
        std::function<void()> task;

        /* 1. Own local deque — LIFO for cache locality. */
        {
            std::lock_guard<std::mutex> lock(local_mutexes_[thread_id]);
            if (!local_queues_[thread_id].empty()) {
                task = std::move(local_queues_[thread_id].back());
                local_queues_[thread_id].pop_back();
                queued_.fetch_sub(1, std::memory_order_relaxed);
            }
        }

        /* 2. Global fallback queue. */
        if (!task) {
            std::lock_guard<std::mutex> lock(global_mutex_);
            if (!global_queue_.empty()) {
                task = std::move(global_queue_.front());
                global_queue_.pop();
                queued_.fetch_sub(1, std::memory_order_relaxed);
            }
        }

        /* 3. Steal from another thread's front — FIFO. */
        if (!task)
            try_steal(thread_id, task);

        /* 4. Nothing found — sleep until new work or shutdown.
              Predicate checks queued_ so workers wake for local-queue submissions,
              not just global-queue submissions. */
        if (!task) {
            std::unique_lock<std::mutex> lock(global_mutex_);
            cv_.wait(lock, [this] {
                return stop_.load() || queued_.load(std::memory_order_acquire) > 0;
            });
            if (stop_.load() && queued_.load() == 0)
                return;
            continue;
        }

        task();
    }
}

template<typename F, typename... Args>
auto ThreadPool::submit(F&& f, Args&&... args)
    -> std::future<std::invoke_result_t<F, Args...>>
{
    using R = std::invoke_result_t<F, Args...>;

    auto task = std::make_shared<std::packaged_task<R()>>(
        std::bind(std::forward<F>(f), std::forward<Args>(args)...)
    );
    std::future<R> future = task->get_future();

    static std::atomic<size_t> counter{0};
    size_t target = counter.fetch_add(1, std::memory_order_relaxed) % num_threads_;

    {
        std::lock_guard<std::mutex> lock(local_mutexes_[target]);
        local_queues_[target].push_back([task]() { (*task)(); });
    }
    /* Increment AFTER push so predicate is never true before task is in queue. */
    queued_.fetch_add(1, std::memory_order_release);
    cv_.notify_one();
    return future;
}
