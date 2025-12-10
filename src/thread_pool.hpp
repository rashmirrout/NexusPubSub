/**
 * @file thread_pool.hpp
 * @brief Internal thread pool for async callback execution.
 *
 * A fixed-size thread pool that executes subscriber callbacks.
 * Designed for efficient scheduling of SubscriberSession work items.
 *
 * @copyright Copyright (c) 2024 NexusPubSub Contributors
 * @license MIT License
 */

#pragma once

#include <atomic>
#include <condition_variable>
#include <cstddef>
#include <functional>
#include <mutex>
#include <queue>
#include <thread>
#include <vector>

namespace nexus {
namespace internal {

/**
 * @class ThreadPool
 * @brief Fixed-size thread pool for async work execution.
 *
 * Features:
 * - Fixed number of worker threads
 * - FIFO task queue
 * - Graceful shutdown (completes pending tasks)
 * - No task rejection (queue grows unbounded)
 */
class ThreadPool {
public:
    using Task = std::function<void()>;

    /**
     * @brief Constructs a thread pool with the specified number of workers.
     * @param numThreads Number of worker threads. Clamped to minimum of 1.
     */
    explicit ThreadPool(std::size_t numThreads);

    /**
     * @brief Destructor - shuts down the pool gracefully.
     */
    ~ThreadPool();

    // Non-copyable, non-movable
    ThreadPool(const ThreadPool&) = delete;
    ThreadPool& operator=(const ThreadPool&) = delete;
    ThreadPool(ThreadPool&&) = delete;
    ThreadPool& operator=(ThreadPool&&) = delete;

    /**
     * @brief Submits a task for execution.
     * @param task The task to execute.
     * @return true if the task was queued, false if the pool is shut down.
     */
    bool submit(Task task);

    /**
     * @brief Gets the number of worker threads.
     */
    [[nodiscard]] std::size_t size() const noexcept { return workers_.size(); }

    /**
     * @brief Gets the number of pending tasks.
     */
    [[nodiscard]] std::size_t pendingCount() const;

    /**
     * @brief Checks if the pool is running.
     */
    [[nodiscard]] bool isRunning() const noexcept {
        return !shutdown_.load(std::memory_order_acquire);
    }

    /**
     * @brief Initiates shutdown.
     *
     * After calling this:
     * - No new tasks will be accepted
     * - Pending tasks will complete
     * - Worker threads will exit after queue is drained
     */
    void shutdown();

    /**
     * @brief Waits for all pending tasks to complete.
     */
    void wait();

private:
    void workerLoop();

    std::vector<std::thread> workers_;
    std::queue<Task> tasks_;

    mutable std::mutex mutex_;
    std::condition_variable condition_;
    std::condition_variable doneCondition_;

    std::atomic<bool> shutdown_{false};
    std::atomic<std::size_t> activeTasks_{0};
};

}  // namespace internal
}  // namespace nexus
