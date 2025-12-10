/**
 * @file test_retained_messages.cpp
 * @brief Unit tests for retained message (latch) behavior.
 *
 * Tests:
 * - Retained messages persist for late subscribers
 * - Non-retained messages do not persist
 * - Retained messages can be overwritten
 * - Retained messages can be cleared
 * - Disabled retained support
 *
 * Coverage Target: Retained message storage and delivery
 */

#include <nexus/nexus.hpp>

#include <gtest/gtest.h>

#include <atomic>
#include <chrono>
#include <string>
#include <thread>

using namespace nexus;

class RetainedMessagesTest : public ::testing::Test {
protected:
    void SetUp() override {
        bus_ = std::make_unique<Bus>();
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
// Basic Retained Behavior
// ----------------------------------------------------------------------------

TEST_F(RetainedMessagesTest, LateSubscriberReceivesRetained) {
    // Publish with retain=true BEFORE subscribing
    bus_->publish<int>("config", std::make_shared<const int>(42), true);
    
    // Now subscribe - should immediately receive the retained message
    bool received = false;
    int value = 0;
    
    auto token = bus_->subscribe<int>("config", [&](auto msg) {
        received = true;
        value = *msg;
    });
    
    waitForDelivery();
    
    EXPECT_TRUE(received);
    EXPECT_EQ(value, 42);
}

TEST_F(RetainedMessagesTest, MultipleLateSub

scribersReceiveSameRetained) {
    bus_->publish<std::string>("config", 
        std::make_shared<const std::string>("initial"), true);
    
    std::atomic<int> count{0};
    std::string value1, value2, value3;
    
    auto token1 = bus_->subscribe<std::string>("config", [&](auto msg) {
        value1 = *msg;
        count++;
    });
    
    auto token2 = bus_->subscribe<std::string>("config", [&](auto msg) {
        value2 = *msg;
        count++;
    });
    
    auto token3 = bus_->subscribe<std::string>("config", [&](auto msg) {
        value3 = *msg;
        count++;
    });
    
    waitForDelivery();
    
    EXPECT_EQ(count, 3);
    EXPECT_EQ(value1, "initial");
    EXPECT_EQ(value2, "initial");
    EXPECT_EQ(value3, "initial");
}

TEST_F(RetainedMessagesTest, EarlySubscriberReceivesNormalAndRetained) {
    std::vector<int> received;
    
    // Subscribe first
    auto token = bus_->subscribe<int>("topic", [&](auto msg) {
        received.push_back(*msg);
    });
    
    // Publish retained
    bus_->publish<int>("topic", std::make_shared<const int>(1), true);
    waitForDelivery();
    
    ASSERT_EQ(received.size(), 1u);
    EXPECT_EQ(received[0], 1);
    
    // Late subscriber should also receive
    std::vector<int> lateReceived;
    auto lateToken = bus_->subscribe<int>("topic", [&](auto msg) {
        lateReceived.push_back(*msg);
    });
    
    waitForDelivery();
    
    ASSERT_EQ(lateReceived.size(), 1u);
    EXPECT_EQ(lateReceived[0], 1);
}

// ----------------------------------------------------------------------------
// Non-Retained Messages
// ----------------------------------------------------------------------------

TEST_F(RetainedMessagesTest, NonRetainedNotPersistedForLateSubscriber) {
    // Publish without retain flag
    bus_->publish<int>("topic", std::make_shared<const int>(99), false);
    
    // Late subscriber should NOT receive
    bool received = false;
    auto token = bus_->subscribe<int>("topic", [&](auto msg) {
        received = true;
    });
    
    waitForDelivery();
    
    EXPECT_FALSE(received);
}

TEST_F(RetainedMessagesTest, DefaultRetainIsFalse) {
    // publish() without explicit retain parameter defaults to false
    bus_->publish<int>("topic", std::make_shared<const int>(99));
    
    bool received = false;
    auto token = bus_->subscribe<int>("topic", [&](auto msg) {
        received = true;
    });
    
    waitForDelivery();
    
    EXPECT_FALSE(received);
}

// ----------------------------------------------------------------------------
// Overwriting Retained Messages
// ----------------------------------------------------------------------------

TEST_F(RetainedMessagesTest, RetainedMessageCanBeOverwritten) {
    // First retained message
    bus_->publish<int>("config", std::make_shared<const int>(1), true);
    
    // Overwrite with new retained message
    bus_->publish<int>("config", std::make_shared<const int>(2), true);
    
    // Late subscriber should receive only the latest
    int received = 0;
    auto token = bus_->subscribe<int>("config", [&](auto msg) {
        received = *msg;
    });
    
    waitForDelivery();
    
    EXPECT_EQ(received, 2);
}

TEST_F(RetainedMessagesTest, NonRetainedDoesNotClearRetained) {
    // First: retained message
    bus_->publish<int>("config", std::make_shared<const int>(1), true);
    
    // Second: non-retained message
    bus_->publish<int>("config", std::make_shared<const int>(2), false);
    
    // Late subscriber should still receive the retained message
    int received = 0;
    auto token = bus_->subscribe<int>("config", [&](auto msg) {
        received = *msg;
    });
    
    waitForDelivery();
    
    // Should receive the original retained message, not the non-retained one
    EXPECT_EQ(received, 1);
}

// ----------------------------------------------------------------------------
// Clearing Retained Messages
// ----------------------------------------------------------------------------

TEST_F(RetainedMessagesTest, ClearRetainedRemovesMessage) {
    bus_->publish<int>("config", std::make_shared<const int>(42), true);
    EXPECT_TRUE(bus_->hasRetained("config"));
    
    bus_->clearRetained("config");
    EXPECT_FALSE(bus_->hasRetained("config"));
    
    // Late subscriber should NOT receive anything
    bool received = false;
    auto token = bus_->subscribe<int>("config", [&](auto msg) {
        received = true;
    });
    
    waitForDelivery();
    EXPECT_FALSE(received);
}

TEST_F(RetainedMessagesTest, ClearAllRetainedRemovesAll) {
    bus_->publish<int>("config1", std::make_shared<const int>(1), true);
    bus_->publish<int>("config2", std::make_shared<const int>(2), true);
    bus_->publish<std::string>("config3", 
        std::make_shared<const std::string>("test"), true);
    
    EXPECT_TRUE(bus_->hasRetained("config1"));
    EXPECT_TRUE(bus_->hasRetained("config2"));
    EXPECT_TRUE(bus_->hasRetained("config3"));
    
    bus_->clearAllRetained();
    
    EXPECT_FALSE(bus_->hasRetained("config1"));
    EXPECT_FALSE(bus_->hasRetained("config2"));
    EXPECT_FALSE(bus_->hasRetained("config3"));
}

TEST_F(RetainedMessagesTest, HasRetainedCorrectForNonExistentTopic) {
    EXPECT_FALSE(bus_->hasRetained("nonexistent"));
}

// ----------------------------------------------------------------------------
// Disabled Retained Support
// ----------------------------------------------------------------------------

TEST_F(RetainedMessagesTest, DisabledRetainedDoesNotStore) {
    BusOptions options;
    options.enable_retained = false;
    Bus bus(options);
    
    // Publish with retain=true, but feature is disabled
    bus.publish<int>("config", std::make_shared<const int>(42), true);
    
    // Late subscriber should NOT receive
    bool received = false;
    auto token = bus.subscribe<int>("config", [&](auto msg) {
        received = true;
    });
    
    std::this_thread::sleep_for(std::chrono::milliseconds(100));
    EXPECT_FALSE(received);
}

// ----------------------------------------------------------------------------
// Multiple Topics
// ----------------------------------------------------------------------------

TEST_F(RetainedMessagesTest, RetainedIndependentPerTopic) {
    bus_->publish<int>("topicA", std::make_shared<const int>(1), true);
    bus_->publish<int>("topicB", std::make_shared<const int>(2), true);
    
    int receivedA = 0;
    int receivedB = 0;
    
    auto tokenA = bus_->subscribe<int>("topicA", [&](auto msg) {
        receivedA = *msg;
    });
    
    auto tokenB = bus_->subscribe<int>("topicB", [&](auto msg) {
        receivedB = *msg;
    });
    
    waitForDelivery();
    
    EXPECT_EQ(receivedA, 1);
    EXPECT_EQ(receivedB, 2);
}

// ----------------------------------------------------------------------------
// Edge Cases
// ----------------------------------------------------------------------------

TEST_F(RetainedMessagesTest, RetainedWithNoSubscribers) {
    // Publishing retained message with no subscribers should still store it
    bus_->publish<int>("config", std::make_shared<const int>(42), true);
    
    EXPECT_TRUE(bus_->hasRetained("config"));
}

TEST_F(RetainedMessagesTest, ClearRetainedOnNonExistentTopic) {
    // Should not crash
    EXPECT_NO_THROW(bus_->clearRetained("nonexistent"));
}

TEST_F(RetainedMessagesTest, SequentialRetainedUpdates) {
    for (int i = 0; i < 10; ++i) {
        bus_->publish<int>("counter", std::make_shared<const int>(i), true);
    }
    
    // Late subscriber should receive only the last one
    int received = -1;
    auto token = bus_->subscribe<int>("counter", [&](auto msg) {
        received = *msg;
    });
    
    waitForDelivery();
    EXPECT_EQ(received, 9);
}

TEST_F(RetainedMessagesTest, RetainedMessageAfterAllUnsubscribe) {
    // Publish retained
    bus_->publish<int>("config", std::make_shared<const int>(42), true);
    
    {
        // Subscribe and then unsubscribe
        auto token = bus_->subscribe<int>("config", [](auto) {});
    }
    
    // Retained message should still exist
    EXPECT_TRUE(bus_->hasRetained("config"));
    
    // New subscriber should receive it
    int received = 0;
    auto token = bus_->subscribe<int>("config", [&](auto msg) {
        received = *msg;
    });
    
    waitForDelivery();
    EXPECT_EQ(received, 42);
}
