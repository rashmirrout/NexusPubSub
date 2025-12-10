/**
 * @file test_scenarios.cpp
 * @brief Integration tests for real-world usage scenarios.
 *
 * Tests:
 * - Recursive publish from callback (deadlock prevention)
 * - High-throughput stress test
 * - Zombie subscriber prevention
 * - Complex multi-topic workflows
 *
 * Coverage Target: End-to-end scenarios, stress testing
 */

#include <nexus/nexus.hpp>

#include <gtest/gtest.h>

#include <atomic>
#include <chrono>
#include <memory>
#include <string>
#include <thread>
#include <vector>

using namespace nexus;

class ScenariosTest : public ::testing::Test {
protected:
    void SetUp() override {
        BusOptions options;
        options.thread_count = 8;
        options.shard_count = 16;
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
// Recursive Publish (Deadlock Prevention)
// ----------------------------------------------------------------------------

TEST_F(ScenariosTest, RecursivePublishNoDeadlock) {
    std::atomic<int> depth{0};
    const int MAX_DEPTH = 5;
    
    std::function<void(std::shared_ptr<const int>)> recursiveCallback;
    recursiveCallback = [&](std::shared_ptr<const int> msg) {
        int currentDepth = *msg;
        depth = std::max(depth.load(), currentDepth);
        
        if (currentDepth < MAX_DEPTH) {
            // Publish from within callback
            bus_->publish<int>("recursive", 
                std::make_shared<const int>(currentDepth + 1));
        }
    };
    
    auto token = bus_->subscribe<int>("recursive", recursiveCallback);
    
    // Start the chain
    bus_->publish<int>("recursive", std::make_shared<const int>(1));
    
    waitForDelivery(1000);
    
    EXPECT_EQ(depth, MAX_DEPTH);
}

TEST_F(ScenariosTest, CrossTopicPublishFromCallback) {
    std::atomic<bool> aReceived{false};
    std::atomic<bool> bReceived{false};
    
    auto tokenA = bus_->subscribe<int>("topicA", [&](auto msg) {
        aReceived = true;
        // Publish to different topic from callback
        bus_->publish<std::string>("topicB", 
            std::make_shared<const std::string>("triggered"));
    });
    
    auto tokenB = bus_->subscribe<std::string>("topicB", [&](auto msg) {
        bReceived = true;
    });
    
    bus_->publish<int>("topicA", std::make_shared<const int>(1));
    
    waitForDelivery();
    
    EXPECT_TRUE(aReceived);
    EXPECT_TRUE(bReceived);
}

// ----------------------------------------------------------------------------
// High-Throughput Stress Test
// ----------------------------------------------------------------------------

TEST_F(ScenariosTest, HighThroughputStressTest) {
    const int SUBSCRIBER_COUNT = 100;
    const int MESSAGE_COUNT = 1000;
    
    std::vector<SubscriptionTokenPtr> tokens;
    std::vector<std::atomic<int>> counters(SUBSCRIBER_COUNT);
    
    for (int i = 0; i < SUBSCRIBER_COUNT; ++i) {
        counters[i] = 0;
    }
    
    // Create many subscribers
    for (int i = 0; i < SUBSCRIBER_COUNT; ++i) {
        tokens.push_back(bus_->subscribe<int>("stress", [&, i](auto msg) {
            ++counters[i];
        }));
    }
    
    // Publish many messages
    auto start = std::chrono::steady_clock::now();
    
    for (int i = 0; i < MESSAGE_COUNT; ++i) {
        bus_->publish<int>("stress", std::make_shared<const int>(i));
    }
    
    // Wait for all deliveries
    std::this_thread::sleep_for(std::chrono::seconds(5));
    
    auto end = std::chrono::steady_clock::now();
    auto duration = std::chrono::duration_cast<std::chrono::milliseconds>(end - start);
    
    // Verify all subscribers received all messages
    for (int i = 0; i < SUBSCRIBER_COUNT; ++i) {
        EXPECT_EQ(counters[i], MESSAGE_COUNT) 
            << "Subscriber " << i << " missed messages";
    }
    
    std::cout << "Throughput test: " << MESSAGE_COUNT << " messages × " 
              << SUBSCRIBER_COUNT << " subscribers in " 
              << duration.count() << "ms\n";
}

TEST_F(ScenariosTest, ConcurrentPublishersAndSubscribers) {
    const int PUBLISHERS = 10;
    const int SUBSCRIBERS = 20;
    const int MESSAGES_PER_PUBLISHER = 100;
    
    std::vector<SubscriptionTokenPtr> tokens;
    std::vector<std::atomic<int>> counters(SUBSCRIBERS);
    
    for (int i = 0; i < SUBSCRIBERS; ++i) {
        counters[i] = 0;
        tokens.push_back(bus_->subscribe<int>("concurrent", [&, i](auto msg) {
            ++counters[i];
        }));
    }
    
    // Launch publishers
    std::vector<std::thread> publishers;
    for (int p = 0; p < PUBLISHERS; ++p) {
        publishers.emplace_back([&, p]() {
            for (int i = 0; i < MESSAGES_PER_PUBLISHER; ++i) {
                bus_->publish<int>("concurrent", 
                    std::make_shared<const int>(p * 1000 + i));
                std::this_thread::sleep_for(std::chrono::microseconds(100));
            }
        });
    }
    
    for (auto& thread : publishers) {
        thread.join();
    }
    
    waitForDelivery(2000);
    
    // Each subscriber should have received all messages
    int expectedTotal = PUBLISHERS * MESSAGES_PER_PUBLISHER;
    for (int i = 0; i < SUBSCRIBERS; ++i) {
        EXPECT_EQ(counters[i], expectedTotal);
    }
}

// ----------------------------------------------------------------------------
// Zombie Subscriber Prevention
// ----------------------------------------------------------------------------

TEST_F(ScenariosTest, ZombiePreventionViaRAII) {
    std::atomic<int> liveCount{0};
    std::atomic<int> zombieCount{0};
    
    {
        // Create subscriber in scope
        auto token = bus_->subscribe<int>("topic", [&](auto) {
            ++liveCount;
        });
        
        bus_->publish<int>("topic", std::make_shared<const int>(1));
        waitForDelivery();
        
        EXPECT_EQ(liveCount, 1);
    }  // Token destroyed, should unsubscribe
    
    // Publish again - should NOT be delivered
    bus_->publish<int>("topic", std::make_shared<const int>(2));
    waitForDelivery();
    
    EXPECT_EQ(liveCount, 1);  // No change
    EXPECT_EQ(bus_->subscriberCount("topic"), 0u);
}

TEST_F(ScenariosTest, SubscriberDestroyedMidDispatch) {
    std::atomic<int> count{0};
    std::atomic<bool> shouldDestroy{false};
    
    auto token = bus_->subscribe<int>("topic", [&](auto msg) {
        ++count;
        std::this_thread::sleep_for(std::chrono::milliseconds(50));
    });
    
    // Queue many messages
    for (int i = 0; i < 100; ++i) {
        bus_->publish<int>("topic", std::make_shared<const int>(i));
    }
    
    // Wait a bit for processing to start
    std::this_thread::sleep_for(std::chrono::milliseconds(100));
    
    // Destroy token while messages are still processing
    token.reset();
    
    waitForDelivery(500);
    
    // Should have processed some but not all messages
    EXPECT_GT(count, 0);
    EXPECT_LT(count, 100);
}

// ----------------------------------------------------------------------------
// Complex Multi-Topic Workflows
// ----------------------------------------------------------------------------

TEST_F(ScenariosTest, PipelinePattern) {
    std::atomic<int> stage1Count{0};
    std::atomic<int> stage2Count{0};
    std::atomic<int> stage3Count{0};
    
    // Stage 1: Input processing
    auto token1 = bus_->subscribe<int>("input", [&](auto msg) {
        ++stage1Count;
        int processed = *msg * 2;
        bus_->publish<int>("stage2", std::make_shared<const int>(processed));
    });
    
    // Stage 2: Transformation
    auto token2 = bus_->subscribe<int>("stage2", [&](auto msg) {
        ++stage2Count;
        int processed = *msg + 10;
        bus_->publish<int>("output", std::make_shared<const int>(processed));
    });
    
    // Stage 3: Output
    std::vector<int> results;
    std::mutex resultsMutex;
    auto token3 = bus_->subscribe<int>("output", [&](auto msg) {
        ++stage3Count;
        std::lock_guard<std::mutex> lock(resultsMutex);
        results.push_back(*msg);
    });
    
    // Feed input
    for (int i = 0; i < 10; ++i) {
        bus_->publish<int>("input", std::make_shared<const int>(i));
    }
    
    waitForDelivery(1000);
    
    EXPECT_EQ(stage1Count, 10);
    EXPECT_EQ(stage2Count, 10);
    EXPECT_EQ(stage3Count, 10);
    
    // Verify transformations
    ASSERT_EQ(results.size(), 10u);
    for (size_t i = 0; i < results.size(); ++i) {
        int expected = static_cast<int>(i) * 2 + 10;
        EXPECT_EQ(results[i], expected);
    }
}

TEST_F(ScenariosTest, FanOutFanInPattern) {
    std::atomic<int> workerCount{0};
    std::atomic<int> aggregatorCount{0};
    
    // Fan-out: Multiple workers
    const int WORKER_COUNT = 5;
    std::vector<SubscriptionTokenPtr> workerTokens;
    
    for (int i = 0; i < WORKER_COUNT; ++i) {
        workerTokens.push_back(bus_->subscribe<int>("work", [&](auto msg) {
            ++workerCount;
            // Simulate work
            std::this_thread::sleep_for(std::chrono::milliseconds(10));
            // Send result
            bus_->publish<int>("results", std::make_shared<const int>(*msg * 2));
        }));
    }
    
    // Fan-in: Single aggregator
    std::vector<int> results;
    std::mutex resultsMutex;
    auto aggregatorToken = bus_->subscribe<int>("results", [&](auto msg) {
        ++aggregatorCount;
        std::lock_guard<std::mutex> lock(resultsMutex);
        results.push_back(*msg);
    });
    
    // Send work
    for (int i = 0; i < 50; ++i) {
        bus_->publish<int>("work", std::make_shared<const int>(i));
    }
    
    waitForDelivery(2000);
    
    // Each worker receives the message (fan-out)
    EXPECT_EQ(workerCount, 50 * WORKER_COUNT);
    
    // Aggregator receives all results (fan-in)
    EXPECT_EQ(aggregatorCount, 50 * WORKER_COUNT);
}

// ----------------------------------------------------------------------------
// Shutdown Behavior
// ----------------------------------------------------------------------------

TEST_F(ScenariosTest, GracefulShutdown) {
    std::atomic<int> count{0};
    
    auto token = bus_->subscribe<int>("topic", [&](auto msg) {
        std::this_thread::sleep_for(std::chrono::milliseconds(50));
        ++count;
    });
    
    // Queue messages
    for (int i = 0; i < 20; ++i) {
        bus_->publish<int>("topic", std::make_shared<const int>(i));
    }
    
    // Initiate shutdown
    bus_->shutdown();
    
    EXPECT_TRUE(bus_->isShuttingDown());
    
    // New publishes should be dropped
    bus_->publish<int>("topic", std::make_shared<const int>(999));
    
    // Wait for pending to complete
    waitForDelivery(2000);
    
    // Should have processed the queued messages, not the post-shutdown one
    EXPECT_EQ(count, 20);
}
