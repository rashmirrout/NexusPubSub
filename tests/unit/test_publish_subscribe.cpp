/**
 * @file test_publish_subscribe.cpp
 * @brief Unit tests for basic publish/subscribe functionality.
 *
 * Tests:
 * - Single publisher, single subscriber
 * - Multiple subscribers to same topic
 * - Multiple topics with isolation
 * - Unsubscribe stops delivery
 * - Different message types
 *
 * Coverage Target: Bus::publish(), Bus::subscribe(), message delivery
 */

#include <nexus/nexus.hpp>

#include <gtest/gtest.h>

#include <atomic>
#include <chrono>
#include <string>
#include <thread>
#include <vector>

using namespace nexus;

class PublishSubscribeTest : public ::testing::Test {
protected:
    void SetUp() override {
        bus_ = std::make_unique<Bus>(BusOptions::single_threaded());
    }

    void TearDown() override {
        bus_.reset();
    }

    void waitForDelivery(int milliseconds = 100) {
        std::this_thread::sleep_for(std::chrono::milliseconds(milliseconds));
    }

    std::unique_ptr<Bus> bus_;
};

// ----------------------------------------------------------------------------
// Basic Publish/Subscribe
// ----------------------------------------------------------------------------

TEST_F(PublishSubscribeTest, SinglePublisherSingleSubscriber) {
    bool received = false;
    int receivedValue = 0;

    auto token = bus_->subscribe<int>("test", [&](auto msg) {
        received = true;
        receivedValue = *msg;
    });

    bus_->publish<int>("test", std::make_shared<const int>(42));
    waitForDelivery();

    EXPECT_TRUE(received);
    EXPECT_EQ(receivedValue, 42);
}

TEST_F(PublishSubscribeTest, MultipleMessages) {
    std::vector<int> received;

    auto token = bus_->subscribe<int>("test", [&](auto msg) {
        received.push_back(*msg);
    });

    bus_->publish<int>("test", std::make_shared<const int>(1));
    bus_->publish<int>("test", std::make_shared<const int>(2));
    bus_->publish<int>("test", std::make_shared<const int>(3));
    
    waitForDelivery();

    ASSERT_EQ(received.size(), 3u);
    EXPECT_EQ(received[0], 1);
    EXPECT_EQ(received[1], 2);
    EXPECT_EQ(received[2], 3);
}

// ----------------------------------------------------------------------------
// Multiple Subscribers
// ----------------------------------------------------------------------------

TEST_F(PublishSubscribeTest, MultipleSubscribersSameTopic) {
    std::atomic<int> count1{0};
    std::atomic<int> count2{0};
    std::atomic<int> count3{0};

    auto token1 = bus_->subscribe<int>("test", [&](auto msg) { count1++; });
    auto token2 = bus_->subscribe<int>("test", [&](auto msg) { count2++; });
    auto token3 = bus_->subscribe<int>("test", [&](auto msg) { count3++; });

    bus_->publish<int>("test", std::make_shared<const int>(1));
    waitForDelivery();

    EXPECT_EQ(count1, 1);
    EXPECT_EQ(count2, 1);
    EXPECT_EQ(count3, 1);
}

TEST_F(PublishSubscribeTest, SubscriberCountCorrect) {
    EXPECT_EQ(bus_->subscriberCount("test"), 0u);
    EXPECT_FALSE(bus_->hasSubscribers("test"));

    auto token1 = bus_->subscribe<int>("test", [](auto) {});
    EXPECT_EQ(bus_->subscriberCount("test"), 1u);
    EXPECT_TRUE(bus_->hasSubscribers("test"));

    auto token2 = bus_->subscribe<int>("test", [](auto) {});
    EXPECT_EQ(bus_->subscriberCount("test"), 2u);

    auto token3 = bus_->subscribe<int>("test", [](auto) {});
    EXPECT_EQ(bus_->subscriberCount("test"), 3u);
}

// ----------------------------------------------------------------------------
// Topic Isolation
// ----------------------------------------------------------------------------

TEST_F(PublishSubscribeTest, DifferentTopicsIsolated) {
    bool receivedA = false;
    bool receivedB = false;

    auto tokenA = bus_->subscribe<int>("topicA", [&](auto) { receivedA = true; });
    auto tokenB = bus_->subscribe<int>("topicB", [&](auto) { receivedB = true; });

    bus_->publish<int>("topicA", std::make_shared<const int>(1));
    waitForDelivery();

    EXPECT_TRUE(receivedA);
    EXPECT_FALSE(receivedB);
}

TEST_F(PublishSubscribeTest, DifferentTypesOnSameTopicFails) {
    // First subscription establishes the type
    auto token1 = bus_->subscribe<int>("mixed", [](auto) {});

    // Second subscription with different type should throw
    EXPECT_THROW(
        bus_->subscribe<std::string>("mixed", [](auto) {}),
        TypeMismatchError
    );
}

// ----------------------------------------------------------------------------
// Unsubscribe
// ----------------------------------------------------------------------------

TEST_F(PublishSubscribeTest, UnsubscribeStopsDelivery) {
    std::atomic<int> count{0};

    {
        auto token = bus_->subscribe<int>("test", [&](auto) { count++; });

        bus_->publish<int>("test", std::make_shared<const int>(1));
        waitForDelivery();
        EXPECT_EQ(count, 1);
    }  // token destroyed, unsubscribes

    bus_->publish<int>("test", std::make_shared<const int>(2));
    waitForDelivery();

    EXPECT_EQ(count, 1);  // Should not receive the second message
    EXPECT_EQ(bus_->subscriberCount("test"), 0u);
}

TEST_F(PublishSubscribeTest, ManualUnsubscribe) {
    std::atomic<int> count{0};

    auto token = bus_->subscribe<int>("test", [&](auto) { count++; });

    bus_->publish<int>("test", std::make_shared<const int>(1));
    waitForDelivery();
    EXPECT_EQ(count, 1);

    token->unsubscribe();

    bus_->publish<int>("test", std::make_shared<const int>(2));
    waitForDelivery();

    EXPECT_EQ(count, 1);  // Should not receive after unsubscribe
}

// ----------------------------------------------------------------------------
// Different Data Types
// ----------------------------------------------------------------------------

TEST_F(PublishSubscribeTest, IntegerMessages) {
    int received = 0;
    auto token = bus_->subscribe<int>("int_topic", [&](auto msg) {
        received = *msg;
    });

    bus_->publish<int>("int_topic", std::make_shared<const int>(12345));
    waitForDelivery();

    EXPECT_EQ(received, 12345);
}

TEST_F(PublishSubscribeTest, StringMessages) {
    std::string received;
    auto token = bus_->subscribe<std::string>("string_topic", [&](auto msg) {
        received = *msg;
    });

    bus_->publish<std::string>("string_topic", 
        std::make_shared<const std::string>("Hello, World!"));
    waitForDelivery();

    EXPECT_EQ(received, "Hello, World!");
}

TEST_F(PublishSubscribeTest, StructMessages) {
    struct Data {
        int x;
        double y;
        std::string z;
    };

    Data received{};
    auto token = bus_->subscribe<Data>("struct_topic", [&](auto msg) {
        received = *msg;
    });

    Data sent{42, 3.14, "test"};
    bus_->publish<Data>("struct_topic", std::make_shared<const Data>(sent));
    waitForDelivery();

    EXPECT_EQ(received.x, 42);
    EXPECT_DOUBLE_EQ(received.y, 3.14);
    EXPECT_EQ(received.z, "test");
}

TEST_F(PublishSubscribeTest, VectorMessages) {
    std::vector<int> received;
    auto token = bus_->subscribe<std::vector<int>>("vector_topic", [&](auto msg) {
        received = *msg;
    });

    std::vector<int> sent{1, 2, 3, 4, 5};
    bus_->publish<std::vector<int>>("vector_topic", 
        std::make_shared<const std::vector<int>>(sent));
    waitForDelivery();

    EXPECT_EQ(received, sent);
}

// ----------------------------------------------------------------------------
// Zero-Copy Verification
// ----------------------------------------------------------------------------

TEST_F(PublishSubscribeTest, ZeroCopySharedPointer) {
    auto original = std::make_shared<const std::string>("shared data");
    const void* originalAddr = original.get();

    const void* receivedAddr = nullptr;
    auto token = bus_->subscribe<std::string>("test", [&](auto msg) {
        receivedAddr = msg.get();
    });

    bus_->publish<std::string>("test", original);
    waitForDelivery();

    // Should be the same pointer (zero-copy)
    EXPECT_EQ(originalAddr, receivedAddr);
}

TEST_F(PublishSubscribeTest, MultipleSubscribersSharePointer) {
    auto original = std::make_shared<const int>(42);
    
    const void* addr1 = nullptr;
    const void* addr2 = nullptr;

    auto token1 = bus_->subscribe<int>("test", [&](auto msg) { addr1 = msg.get(); });
    auto token2 = bus_->subscribe<int>("test", [&](auto msg) { addr2 = msg.get(); });

    bus_->publish<int>("test", original);
    waitForDelivery();

    EXPECT_EQ(addr1, original.get());
    EXPECT_EQ(addr2, original.get());
    EXPECT_EQ(addr1, addr2);
}

// ----------------------------------------------------------------------------
// Edge Cases
// ----------------------------------------------------------------------------

TEST_F(PublishSubscribeTest, PublishToTopicWithNoSubscribers) {
    // Should not crash
    EXPECT_NO_THROW(
        bus_->publish<int>("nonexistent", std::make_shared<const int>(1))
    );
}

TEST_F(PublishSubscribeTest, SubscribeWithNullCallback) {
    // Callback can be empty function, but shouldn't crash when called
    auto token = bus_->subscribe<int>("test", [](auto) {});
    
    EXPECT_NO_THROW(
        bus_->publish<int>("test", std::make_shared<const int>(1))
    );
    waitForDelivery();
}

TEST_F(PublishSubscribeTest, EmptyTopicName) {
    // Empty topic name should work (it's just a string)
    bool received = false;
    auto token = bus_->subscribe<int>("", [&](auto) { received = true; });
    bus_->publish<int>("", std::make_shared<const int>(1));
    waitForDelivery();
    
    EXPECT_TRUE(received);
}

TEST_F(PublishSubscribeTest, VeryLongTopicName) {
    std::string longTopic(1000, 'x');
    bool received = false;
    
    auto token = bus_->subscribe<int>(longTopic, [&](auto) { received = true; });
    bus_->publish<int>(longTopic, std::make_shared<const int>(1));
    waitForDelivery();
    
    EXPECT_TRUE(received);
}
