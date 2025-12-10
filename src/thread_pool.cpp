/**
 * @file thread_pool.cpp
 * @brief Implementation of ThreadPool.
 *
 * @copyright Copyright (c) 2024 NexusPubSub Contributors
 * @license MIT License
 */

#include "thread_pool.hpp"

#include <algorithm>

namespace nexus {
namespace internal {

ThreadPool::ThreadPool(std::size_t numThreads) {
    // Ensure at least 1 thread
    numThreads = std::max<std::size_t>(numThreads, 1);

    workers_.reserve(numThreads);
    for (std::size_t i = 0; i < numThreads; ++i) {
        workers_.emplace_back([this] { workerLoop(); });
    }
}

ThreadPool::~ThreadPool() {
    shutdown();

    // Join all workers
    for (auto& worker : workers_) {
        if (worker.joinable()) {
            worker.join();
        }
    }
}

bool ThreadPool::submit(Task task) {
    if (shutdown_.load(std::memory_order_acquire)) {
        return false;
    }

    {
        std::lock_guard<std::mutex> lock(mutex_);
        tasks_.push(std::move(task));
    }
    condition_.notify_one();
    return true;
}

std::size_t ThreadPool::pendingCount() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return tasks_.size();
}

void ThreadPool::shutdown() {
    shutdown_.store(true, std::memory_order_release);
    condition_.notify_all();
}

void ThreadPool::wait() {
    std::unique_lock<std::mutex> lock(mutex_);
    doneCondition_.wait(lock, [this] {
        return tasks_.empty() && activeTasks_.load(std::memory_order_acquire) == 0;
    });
}

void ThreadPool::workerLoop() {
    while (true) {
        Task task;

        {
            std::unique_lock<std::mutex> lock(mutex_);
            condition_.wait(lock, [this] {
                return shutdown_.load(std::memory_order_acquire) || !tasks_.empty();
            });

            // Check for shutdown with empty queue
            if (shutdown_.load(std::memory_order_acquire) && tasks_.empty()) {
                return;
            }

            if (tasks_.empty()) {
                continue;
            }

            task = std::move(tasks_.front());
            tasks_.pop();
            activeTasks_.fetch_add(1, std::memory_order_acq_rel);
        }

        // Execute task outside the lock
        if (task) {
            try {
                task();
            } catch (...) {
                // Swallow exceptions from tasks
            }
        }

        // Decrement active count and notify waiters
        if (activeTasks_.fetch_sub(1, std::memory_order_acq_rel) == 1) {
            std::lock_guard<std::mutex> lock(mutex_);
            if (tasks_.empty()) {
                doneCondition_.notify_all();
            }
        }
    }
}

}  // namespace internal
}  // namespace nexus
