/**
 * @file test_thread_pool.cpp
 * @brief Unit tests for ThreadPool implementation.
 *
 * Tests:
 * - Task execution
 * - Pool shutdown
 * - Pending task count
 * - Graceful completion
 *
 * Coverage Target: ThreadPool internals
 */

#include "thread_pool.hpp"

#include <gtest/gtest.h>

#include <atomic>
#include <chrono>
#include <thread>
#include <vector>

using namespace nexus::internal;

class ThreadPoolTest : public ::testing::Test {
protected:
    void waitFor(int milliseconds) {
        std::this_thread::sleep_for(std::chrono::milliseconds(milliseconds));
    }
};

TEST_F(ThreadPoolTest, ConstructionWithVariousThreadCounts) {
    EXPECT_NO_THROW(ThreadPool pool(1));
    EXPECT_NO_THROW(ThreadPool pool(4));
    EXPECT_NO_THROW(ThreadPool pool(16));
}

TEST_F(ThreadPoolTest, TasksExecute) {
    ThreadPool pool(2);
    std::atomic<int> count{0};
    
    for (int i = 0; i < 10; ++i) {
        pool.submit([&count]() {
            ++count;
        });
    }
    
    pool.wait();
    EXPECT_EQ(count, 10);
}

TEST_F(ThreadPoolTest, ConcurrentExecution) {
    ThreadPool pool(4);
    std::atomic<int> concurrent{0};
    std::atomic<int> maxConcurrent{0};
    
    for (int i = 0; i < 20; ++i) {
        pool.submit([&]() {
            int current = ++concurrent;
            
            int expected = maxConcurrent.load();
            while (current > expected && 
                   !maxConcurrent.compare_exchange_weak(expected, current)) {
                expected = maxConcurrent.load();
            }
            
            std::this_thread::sleep_for(std::chrono::milliseconds(10));
            --concurrent;
        });
    }
    
    pool.wait();
    EXPECT_GE(maxConcurrent, 2);  // Should see some concurrency
}

TEST_F(ThreadPoolTest, ShutdownWaitsForCompletion) {
    ThreadPool pool(2);
    std::atomic<int> completed{0};
    
    for (int i = 0; i < 5; ++i) {
        pool.submit([&]() {
            std::this_thread::sleep_for(std::chrono::milliseconds(50));
            ++completed;
        });
    }
    
    pool.shutdown();
    // Shutdown should wait for tasks to complete
    
    EXPECT_EQ(completed, 5);
}

TEST_F(ThreadPoolTest, SubmitAfterShutdownFails) {
    ThreadPool pool(2);
    pool.shutdown();
    
    bool submitted = pool.submit([]() {});
    EXPECT_FALSE(submitted);
}

TEST_F(ThreadPoolTest, PendingCountCorrect) {
    ThreadPool pool(1);  // Single thread to control execution
    std::atomic<bool> block{true};
    
    // Submit blocking task
    pool.submit([&]() {
        while (block.load()) {
            std::this_thread::sleep_for(std::chrono::milliseconds(10));
        }
    });
    
    // Submit more tasks (will queue)
    for (int i = 0; i < 5; ++i) {
        pool.submit([]() {});
    }
    
    waitFor(50);
    
    // Should have 5 pending (one is executing)
    EXPECT_EQ(pool.pendingCount(), 5u);
    
    block = false;
    pool.wait();
    EXPECT_EQ(pool.pendingCount(), 0u);
}

TEST_F(ThreadPoolTest, ExceptionInTaskDoesNotCrash) {
    ThreadPool pool(2);
    std::atomic<int> count{0};
    
    pool.submit([]() {
        throw std::runtime_error("Test exception");
    });
    
    pool.submit([&]() {
        ++count;
    });
    
    pool.wait();
    
    // Second task should still execute despite first throwing
    EXPECT_EQ(count, 1);
}

TEST_F(ThreadPoolTest, DestructorWaitsForTasks) {
    std::atomic<int> completed{0};
    
    {
        ThreadPool pool(2);
        
        for (int i = 0; i < 10; ++i) {
            pool.submit([&]() {
                std::this_thread::sleep_for(std::chrono::milliseconds(20));
                ++completed;
            });
        }
        
        // Destructor should wait for all tasks
    }
    
    EXPECT_EQ(completed, 10);
}
