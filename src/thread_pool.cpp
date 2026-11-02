#include "thread_pool.h"

namespace tpool {

ThreadPool::ThreadPool(std::size_t max_threads) : max_threads_(max_threads) {
    if (max_threads_ == 0) {
        throw std::invalid_argument("ThreadPool: max_threads должен быть >= 1");
    }
    workers_.reserve(max_threads_);
    for (std::size_t i = 0; i < max_threads_; ++i) {
        workers_.emplace_back([this] { worker_loop(); });
    }
}

ThreadPool::~ThreadPool() {
    {
        std::lock_guard<std::mutex> lock(mutex_);
        stop_ = true;
    }
    cv_.notify_all();
    for (std::thread& worker : workers_) {
        if (worker.joinable()) {
            worker.join();
        }
    }
}

void ThreadPool::worker_loop() {
    for (;;) {
        std::function<void()> task;
        {
            std::unique_lock<std::mutex> lock(mutex_);
            cv_.wait(lock, [this] { return stop_ || !tasks_.empty(); });
            if (stop_ && tasks_.empty()) {
                return;  // Корректный выход: очередь пуста, остановка началась.
            }
            task = std::move(tasks_.front());
            tasks_.pop();
        }
        task();
        {
            std::lock_guard<std::mutex> lock(mutex_);
            --pending_;
            if (pending_ == 0) {
                done_cv_.notify_all();
            }
        }
    }
}

void ThreadPool::wait_all() {
    std::unique_lock<std::mutex> lock(mutex_);
    done_cv_.wait(lock, [this] { return pending_ == 0; });
}

std::size_t ThreadPool::max_threads() const noexcept {
    return max_threads_;
}

}  // namespace tpool
