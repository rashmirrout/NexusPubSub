/**
 * @file test_strand_ordering.cpp
 * @brief Unit tests for strand-based sequential message delivery.
 *
 * Tests:
 * - Messages arrive in FIFO order per subscriber
 * - Single subscriber callback never concurrent with itself
 * - Multiple subscribers can run concurrently
 * - Rapid sequential publishes maintain order
 *
 * Coverage Target: Strand pattern, SubscriberSession ordering
 */

#include <nexus/nexus.hpp>

#include <gtest/gtest.h>

#include <atomic>
#include <chrono>
#include <mutex>
#include <thread>
#include <vector>

using namespace nexus;

class StrandOrderingTest : public ::testing::Test {
protected:
    void SetUp() override {
        BusOptions options;
        options.thread_count = 4;  // Multiple threads for concurrency testing
        bus_ = std::make_unique<Bus>(options);
    }

    void TearDown() override {
        bus_.reset();
    }

    void waitForDelivery(int milliseconds = 200) {
        std::this_thread::sleep_for(std::chrono::milliseconds(milliseconds));
    }

    std::unique_ptr<Bus> bus_;
};

// ----------------------------------------------------------------------------
// FIFO Ordering
// ----------------------------------------------------------------------------

TEST_F(StrandOrderingTest, MessagesArriveInOrder) {
    std::vector<int> received;
    std::mutex mutex;
    
    auto token = bus_->subscribe<int>("topic", [&](auto msg) {
        std::lock_guard<std::mutex> lock(mutex);
        received.push_back(*msg);
    });
    
    // Publish sequence
    for (int i = 1; i <= 100; ++i) {
        bus_->publish<int>("topic", std::make_shared<const int>(i));
    }
    
    waitForDelivery(500);
    
    // Verify order
    ASSERT_EQ(received.size(), 100u);
    for (size_t i = 0; i < received.size(); ++i) {
        EXPECT_EQ(received[i], static_cast<int>(i + 1));
    }
}

TEST_F(StrandOrderingTest, RapidPublishMaintainsOrder) {
    std::vector<int> received;
    std::mutex mutex;
    
    auto token = bus_->subscribe<int>("topic", [&](auto msg) {
        std::lock_guard<std::mutex> lock(mutex);
        received.push_back(*msg);
    });
    
    // Rapid-fire publishes with no delays
    for (int i = 0; i < 1000; ++i) {
        bus_->publish<int>("topic", std::make_shared<const int>(i));
    }
    
    waitForDelivery(1000);
    
    ASSERT_EQ(received.size(), 1000u);
    
    // Check strict ordering
    for (size_t i = 0; i < received.size(); ++i) {
        if (received[i] != static_cast<int>(i)) {
            FAIL() << "Out of order at index " << i 
                   << ": expected " << i << ", got " << received[i];
        }
    }
}

// ----------------------------------------------------------------------------
// No Concurrent Callbacks (Strand Semantics)
// ----------------------------------------------------------------------------

TEST_F(StrandOrderingTest, SingleSubscriberNeverConcurrent) {
    std::atomic<int> concurrentCount{0};
    std::atomic<int> maxConcurrent{0};
    std::atomic<int> totalReceived{0};
    
    auto token = bus_->subscribe<int>("topic", [&](auto msg) {
        int current = ++concurrentCount;
        
        // Track maximum concurrency
        int expected = maxConcurrent.load();
        while (current > expected && 
               !maxConcurrent.compare_exchange_weak(expected, current)) {
            expected = maxConcurrent.load();
        }
        
        // Simulate work
        std::this_thread::sleep_for(std::chrono::microseconds(100));
        
        --concurrentCount;
        ++totalReceived;
    });
    
    // Publish many messages rapidly
    for (int i = 0; i < 100; ++i) {
        bus_->publish<int>("topic", std::make_shared<const int>(i));
    }
    
    waitForDelivery(2000);
    
    // For a single subscriber, concurrency should NEVER exceed 1
    EXPECT_EQ(maxConcurrent, 1);
    EXPECT_EQ(totalReceived, 100);
}

TEST_F(StrandOrderingTest, CallbackCannotInterleaveSelf) {
    std::atomic<bool> isExecuting{false};
    std::atomic<int> violationCount{0};
    std::atomic<int> received{0};
    
    auto token = bus_->subscribe<int>("topic", [&](auto msg) {
        // Try to detect concurrent execution
        bool expected = false;
        if (!isExecuting.compare_exchange_strong(expected, true)) {
            ++violationCount;  // Concurrent execution detected!
        }
        
        // Simulate some work
        std::this_thread::sleep_for(std::chrono::microseconds(50));
        
        isExecuting = false;
        ++received;
    });
    
    // Rapid publishes
    for (int i = 0; i < 200; ++i) {
        bus_->publish<int>("topic", std::make_shared<const int>(i));
    }
    
    waitForDelivery(2000);
    
    EXPECT_EQ(violationCount, 0) << "Detected concurrent callback executions!";
    EXPECT_EQ(received, 200);
}

// ----------------------------------------------------------------------------
// Multiple Subscribers CAN Run Concurrently
// ----------------------------------------------------------------------------

TEST_F(StrandOrderingTest, DifferentSubscribersConcurrent) {
    std::atomic<int> concurrent1{0};
    std::atomic<int> concurrent2{0};
    std::atomic<int> maxCombinedConcurrent{0};
    
    auto token1 = bus_->subscribe<int>("topic", [&](auto msg) {
        ++concurrent1;
        int combined = concurrent1 + concurrent2;
        
        int expected = maxCombinedConcurrent.load();
        while (combined > expected && 
               !maxCombinedConcurrent.compare_exchange_weak(expected, combined)) {
            expected = maxCombinedConcurrent.load();
        }
        
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
        --concurrent1;
    });
    
    auto token2 = bus_->subscribe<int>("topic", [&](auto msg) {
        ++concurrent2;
        int combined = concurrent1 + concurrent2;
        
        int expected = maxCombinedConcurrent.load();
        while (combined > expected && 
               !maxCombinedConcurrent.compare_exchange_weak(expected, combined)) {
            expected = maxCombinedConcurrent.load();
        }
        
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
        --concurrent2;
    });
    
    // Publish messages
    for (int i = 0; i < 20; ++i) {
        bus_->publish<int>("topic", std::make_shared<const int>(i));
    }
    
    waitForDelivery(1000);
    
    // Different subscribers SHOULD run concurrently
    // (max combined should be 2 if they overlap)
    EXPECT_GE(maxCombinedConcurrent, 2);
}

// ----------------------------------------------------------------------------
// Ordering Under Load
// ----------------------------------------------------------------------------

TEST_F(StrandOrderingTest, OrderingUnderHighLoad) {
    const int MESSAGE_COUNT = 500;
    std::vector<int> received;
    std::mutex mutex;
    
    auto token = bus_->subscribe<int>("topic", [&](auto msg) {
        // Simulate variable processing time
        std::this_thread::sleep_for(
            std::chrono::microseconds(*msg % 10)
        );
        
        std::lock_guard<std::mutex> lock(mutex);
        received.push_back(*msg);
    });
    
    // Publish from multiple threads simultaneously
    std::vector<std::thread> publishers;
    std::atomic<int> counter{0};
    
    for (int t = 0; t < 4; ++t) {
        publishers.emplace_back([&]() {
            for (int i = 0; i < MESSAGE_COUNT / 4; ++i) {
                int value = counter++;
                bus_->publish<int>("topic", std::make_shared<const int>(value));
            }
        });
    }
    
    for (auto& thread : publishers) {
        thread.join();
    }
    
    waitForDelivery(2000);
    
    ASSERT_EQ(received.size(), static_cast<size_t>(MESSAGE_COUNT));
    
    // Verify all messages received (order may vary due to concurrent publishers)
    std::vector<int> sorted = received;
    std::sort(sorted.begin(), sorted.end());
    
    for (int i = 0; i < MESSAGE_COUNT; ++i) {
        EXPECT_EQ(sorted[i], i);
    }
}

// ----------------------------------------------------------------------------
// Per-Subscriber Ordering
// ----------------------------------------------------------------------------

TEST_F(StrandOrderingTest, EachSubscriberSeesCorrectOrder) {
    std::vector<int> received1;
    std::vector<int> received2;
    std::vector<int> received3;
    
    std::mutex mutex1, mutex2, mutex3;
    
    auto token1 = bus_->subscribe<int>("topic", [&](auto msg) {
        std::lock_guard<std::mutex> lock(mutex1);
        received1.push_back(*msg);
    });
    
    auto token2 = bus_->subscribe<int>("topic", [&](auto msg) {
        std::lock_guard<std::mutex> lock(mutex2);
        received2.push_back(*msg);
    });
    
    auto token3 = bus_->subscribe<int>("topic", [&](auto msg) {
        std::lock_guard<std::mutex> lock(mutex3);
        received3.push_back(*msg);
    });
    
    // Publish sequence
    for (int i = 0; i < 100; ++i) {
        bus_->publish<int>("topic", std::make_shared<const int>(i));
    }
    
    waitForDelivery(500);
    
    // Each subscriber should see the same ordered sequence
    ASSERT_EQ(received1.size(), 100u);
    ASSERT_EQ(received2.size(), 100u);
    ASSERT_EQ(received3.size(), 100u);
    
    for (size_t i = 0; i < 100; ++i) {
        EXPECT_EQ(received1[i], static_cast<int>(i));
        EXPECT_EQ(received2[i], static_cast<int>(i));
        EXPECT_EQ(received3[i], static_cast<int>(i));
    }
}

// ----------------------------------------------------------------------------
// Edge Cases
// ----------------------------------------------------------------------------

TEST_F(StrandOrderingTest, SlowSubscriberDoesNotBlockFast) {
    std::atomic<int> slowCount{0};
    std::atomic<int> fastCount{0};
    
    auto slowToken = bus_->subscribe<int>("topic", [&](auto msg) {
        std::this_thread::sleep_for(std::chrono::milliseconds(50));
        ++slowCount;
    });
    
    auto fastToken = bus_->subscribe<int>("topic", [&](auto msg) {
        ++fastCount;
    });
    
    // Publish a few messages
    for (int i = 0; i < 10; ++i) {
        bus_->publish<int>("topic", std::make_shared<const int>(i));
    }
    
    // Wait a short time
    std::this_thread::sleep_for(std::chrono::milliseconds(200));
    
    // Fast subscriber should have received all messages
    EXPECT_EQ(fastCount, 10);
    
    // Slow subscriber may still be processing
    EXPECT_GT(slowCount, 0);
    EXPECT_LE(slowCount, 10);
    
    // Wait for slow subscriber to finish
    waitForDelivery(1000);
    EXPECT_EQ(slowCount, 10);
}

TEST_F(StrandOrderingTest, UnsubscribeDuringProcessing) {
    std::atomic<int> count{0};
    std::atomic<bool> shouldUnsubscribe{false};
    
    auto token = bus_->subscribe<int>("topic", [&](auto msg) {
        ++count;
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
        
        if (shouldUnsubscribe.load()) {
            // Note: Unsubscribing from within callback is generally
            // not recommended, but should be handled gracefully
        }
    });
    
    // Publish messages
    for (int i = 0; i < 50; ++i) {
        bus_->publish<int>("topic", std::make_shared<const int>(i));
    }
    
    // Wait a bit, then signal unsubscribe
    std::this_thread::sleep_for(std::chrono::milliseconds(100));
    shouldUnsubscribe = true;
    
    // Destroy token while messages may still be queued
    token.reset();
    
    waitForDelivery(500);
    
    // Should have processed some but not necessarily all messages
    EXPECT_GT(count, 0);
}
