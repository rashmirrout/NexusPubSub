/**
 * @file test_subscription_token.cpp
 * @brief Unit tests for SubscriptionToken RAII behavior.
 *
 * Tests:
 * - RAII unsubscribe on destruction
 * - Move semantics
 * - Manual unsubscribe
 * - Double-destroy safety
 * - Token validity
 *
 * Coverage Target: SubscriptionToken lifecycle
 */

#include <nexus/nexus.hpp>

#include <gtest/gtest.h>

#include <atomic>
#include <chrono>
#include <memory>
#include <thread>

using namespace nexus;

class SubscriptionTokenTest : public ::testing::Test {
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
// RAII Behavior
// ----------------------------------------------------------------------------

TEST_F(SubscriptionTokenTest, DestructionUnsubscribes) {
    std::atomic<int> count{0};
    
    {
        auto token = bus_->subscribe<int>("topic", [&](auto) { count++; });
        
        bus_->publish<int>("topic", std::make_shared<const int>(1));
        waitForDelivery();
        
        EXPECT_EQ(count, 1);
    }  // token destroyed here
    
    // Publish again - should NOT be received
    bus_->publish<int>("topic", std::make_shared<const int>(2));
    waitForDelivery();
    
    EXPECT_EQ(count, 1);  // Still 1, not 2
    EXPECT_EQ(bus_->subscriberCount("topic"), 0u);
}

TEST_F(SubscriptionTokenTest, MultipleTokensIndependent) {
    std::atomic<int> count1{0};
    std::atomic<int> count2{0};
    
    auto token1 = bus_->subscribe<int>("topic", [&](auto) { count1++; });
    auto token2 = bus_->subscribe<int>("topic", [&](auto) { count2++; });
    
    bus_->publish<int>("topic", std::make_shared<const int>(1));
    waitForDelivery();
    
    EXPECT_EQ(count1, 1);
    EXPECT_EQ(count2, 1);
    
    // Destroy token1
    token1.reset();
    
    bus_->publish<int>("topic", std::make_shared<const int>(2));
    waitForDelivery();
    
    EXPECT_EQ(count1, 1);  // No change
    EXPECT_EQ(count2, 2);  // Still receiving
}

TEST_F(SubscriptionTokenTest, TokenAsClassMember) {
    struct Subscriber {
        Bus* bus;
        std::atomic<int> count{0};
        SubscriptionTokenPtr token;
        
        Subscriber(Bus* b) : bus(b) {
            token = bus->subscribe<int>("topic", [this](auto) {
                count++;
            });
        }
        
        // Default destructor will destroy token, auto-unsubscribing
    };
    
    {
        Subscriber sub(bus_.get());
        
        bus_->publish<int>("topic", std::make_shared<const int>(1));
        waitForDelivery();
        
        EXPECT_EQ(sub.count, 1);
    }  // sub destroyed, token destroyed, unsubscribed
    
    bus_->publish<int>("topic", std::make_shared<const int>(2));
    waitForDelivery();
    
    EXPECT_EQ(bus_->subscriberCount("topic"), 0u);
}

// ----------------------------------------------------------------------------
// Move Semantics
// ----------------------------------------------------------------------------

TEST_F(SubscriptionTokenTest, MoveConstruction) {
    std::atomic<int> count{0};
    
    auto token1 = bus_->subscribe<int>("topic", [&](auto) { count++; });
    auto id1 = token1->id();
    
    // Move construct token2 from token1
    auto token2 = std::move(token1);
    
    EXPECT_FALSE(token1->valid());  // token1 is now invalid
    EXPECT_TRUE(token2->valid());   // token2 owns the subscription
    EXPECT_EQ(token2->id(), id1);
    
    bus_->publish<int>("topic", std::make_shared<const int>(1));
    waitForDelivery();
    
    EXPECT_EQ(count, 1);
    
    // Destroying token1 should be safe (no double-unsubscribe)
    token1.reset();
    
    bus_->publish<int>("topic", std::make_shared<const int>(2));
    waitForDelivery();
    
    EXPECT_EQ(count, 2);  // Still receiving via token2
}

TEST_F(SubscriptionTokenTest, MoveAssignment) {
    std::atomic<int> count1{0};
    std::atomic<int> count2{0};
    
    auto token1 = bus_->subscribe<int>("topic", [&](auto) { count1++; });
    auto token2 = bus_->subscribe<int>("topic", [&](auto) { count2++; });
    
    bus_->publish<int>("topic", std::make_shared<const int>(1));
    waitForDelivery();
    
    EXPECT_EQ(count1, 1);
    EXPECT_EQ(count2, 1);
    
    // Move assign: token2 takes ownership of token1's subscription
    // token2's original subscription should be unsubscribed
    token2 = std::move(token1);
    
    bus_->publish<int>("topic", std::make_shared<const int>(2));
    waitForDelivery();
    
    EXPECT_EQ(count1, 2);  // Still receiving (moved to token2)
    EXPECT_EQ(count2, 1);  // No longer receiving (was unsubscribed)
}

TEST_F(SubscriptionTokenTest, SelfMoveAssignment) {
    std::atomic<int> count{0};
    auto token = bus_->subscribe<int>("topic", [&](auto) { count++; });
    
    // Self-assignment should be safe
    #pragma GCC diagnostic push
    #pragma GCC diagnostic ignored "-Wself-move"
    token = std::move(token);
    #pragma GCC diagnostic pop
    
    // Should still work
    bus_->publish<int>("topic", std::make_shared<const int>(1));
    waitForDelivery();
    
    EXPECT_GE(count, 1);  // May vary based on implementation
}

// ----------------------------------------------------------------------------
// Manual Unsubscribe
// ----------------------------------------------------------------------------

TEST_F(SubscriptionTokenTest, ManualUnsubscribe) {
    std::atomic<int> count{0};
    auto token = bus_->subscribe<int>("topic", [&](auto) { count++; });
    
    EXPECT_TRUE(token->valid());
    
    bus_->publish<int>("topic", std::make_shared<const int>(1));
    waitForDelivery();
    EXPECT_EQ(count, 1);
    
    // Manually unsubscribe
    token->unsubscribe();
    
    EXPECT_FALSE(token->valid());
    
    bus_->publish<int>("topic", std::make_shared<const int>(2));
    waitForDelivery();
    
    EXPECT_EQ(count, 1);  // No change
}

TEST_F(SubscriptionTokenTest, UnsubscribeTwiceIsSafe) {
    std::atomic<int> count{0};
    auto token = bus_->subscribe<int>("topic", [&](auto) { count++; });
    
    token->unsubscribe();
    
    // Second unsubscribe should be safe
    EXPECT_NO_THROW(token->unsubscribe());
    
    EXPECT_FALSE(token->valid());
}

TEST_F(SubscriptionTokenTest, DestructionAfterUnsubscribeIsSafe) {
    std::atomic<int> count{0};
    
    {
        auto token = bus_->subscribe<int>("topic", [&](auto) { count++; });
        token->unsubscribe();
    }  // Destructor called on already-unsubscribed token
    
    // Should not crash
    SUCCEED();
}

// ----------------------------------------------------------------------------
// Token Validity
// ----------------------------------------------------------------------------

TEST_F(SubscriptionTokenTest, ValidTokenAfterConstruction) {
    auto token = bus_->subscribe<int>("topic", [](auto) {});
    
    EXPECT_TRUE(token->valid());
    EXPECT_TRUE(static_cast<bool>(*token));  // operator bool
    EXPECT_NE(token->id(), 0u);
    EXPECT_EQ(token->topic(), "topic");
}

TEST_F(SubscriptionTokenTest, InvalidTokenAfterUnsubscribe) {
    auto token = bus_->subscribe<int>("topic", [](auto) {});
    token->unsubscribe();
    
    EXPECT_FALSE(token->valid());
    EXPECT_FALSE(static_cast<bool>(*token));
}

TEST_F(SubscriptionTokenTest, InvalidTokenAfterMove) {
    auto token1 = bus_->subscribe<int>("topic", [](auto) {});
    auto token2 = std::move(token1);
    
    EXPECT_FALSE(token1->valid());
    EXPECT_TRUE(token2->valid());
}

TEST_F(SubscriptionTokenTest, UniqueIDsGenerated) {
    auto token1 = bus_->subscribe<int>("topic", [](auto) {});
    auto token2 = bus_->subscribe<int>("topic", [](auto) {});
    auto token3 = bus_->subscribe<int>("topic", [](auto) {});
    
    EXPECT_NE(token1->id(), token2->id());
    EXPECT_NE(token2->id(), token3->id());
    EXPECT_NE(token1->id(), token3->id());
}

// ----------------------------------------------------------------------------
// Release (intentional leak)
// ----------------------------------------------------------------------------

TEST_F(SubscriptionTokenTest, ReleaseDoesNotUnsubscribe) {
    std::atomic<int> count{0};
    
    {
        auto token = bus_->subscribe<int>("topic", [&](auto) { count++; });
        token->release();  // Intentionally abandon subscription
        
        EXPECT_FALSE(token->valid());
    }  // token destroyed, but subscription remains
    
    // Subscription should still be active (WARNING: memory leak potential)
    bus_->publish<int>("topic", std::make_shared<const int>(1));
    waitForDelivery();
    
    EXPECT_EQ(count, 1);  // Still received!
    EXPECT_EQ(bus_->subscriberCount("topic"), 1u);
}

// ----------------------------------------------------------------------------
// Edge Cases
// ----------------------------------------------------------------------------

TEST_F(SubscriptionTokenTest, NullptrTokenSafe) {
    SubscriptionTokenPtr token;  // nullptr
    
    EXPECT_EQ(token.get(), nullptr);
    
    // These should be safe (though unusual usage)
    if (token) {
        FAIL() << "Nullptr token should be falsy";
    }
}

TEST_F(SubscriptionTokenTest, ResetTokenUnsubscribes) {
    std::atomic<int> count{0};
    auto token = bus_->subscribe<int>("topic", [&](auto) { count++; });
    
    bus_->publish<int>("topic", std::make_shared<const int>(1));
    waitForDelivery();
    EXPECT_EQ(count, 1);
    
    token.reset();  // Destroy the shared_ptr
    
    bus_->publish<int>("topic", std::make_shared<const int>(2));
    waitForDelivery();
    
    EXPECT_EQ(count, 1);
    EXPECT_EQ(bus_->subscriberCount("topic"), 0u);
}

TEST_F(SubscriptionTokenTest, TokenOutlivesCallback) {
    std::atomic<int> count{0};
    SubscriptionTokenPtr token;
    
    {
        // Lambda captures local variable by reference
        int local = 42;
        token = bus_->subscribe<int>("topic", [&](auto) {
            count++;
            // Accessing 'local' here is dangerous if it goes out of scope
        });
    }  // 'local' destroyed, but token still alive
    
    // Publishing will invoke callback with dangling reference
    // This is a USER error, but token should handle destruction safely
    token.reset();
    
    SUCCEED();  // Should not crash during unsubscribe
}
