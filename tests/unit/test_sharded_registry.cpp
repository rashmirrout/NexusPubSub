/**
 * @file test_sharded_registry.cpp
 * @brief Unit tests for the sharded topic registry.
 *
 * Tests:
 * - Topics distribute across shards
 * - Concurrent topic creation
 * - Shard count rounding to power of 2
 *
 * Coverage Target: TopicRegistry internals
 */

#include "topic_registry.hpp"

#include <gtest/gtest.h>

#include <thread>
#include <vector>

using namespace nexus::internal;

class ShardedRegistryTest : public ::testing::Test {};

TEST_F(ShardedRegistryTest, ConstructionWithVariousShardCounts) {
    EXPECT_NO_THROW(TopicRegistry reg(1));
    EXPECT_NO_THROW(TopicRegistry reg(16));
    EXPECT_NO_THROW(TopicRegistry reg(64));
}

TEST_F(ShardedRegistryTest, ShardCountRoundedToPowerOf2) {
    TopicRegistry reg(7);  // Should round up to 8
    EXPECT_EQ(reg.shardCount(), 8u);
    
    TopicRegistry reg2(15);  // Should round up to 16
    EXPECT_EQ(reg2.shardCount(), 16u);
}

TEST_F(ShardedRegistryTest, TypeRegistration) {
    TopicRegistry reg(16);
    
    bool success = reg.registerType("topic", std::type_index(typeid(int)));
    EXPECT_TRUE(success);
    
    EXPECT_TRUE(reg.hasType("topic"));
    EXPECT_EQ(reg.getType("topic"), std::type_index(typeid(int)));
}

TEST_F(ShardedRegistryTest, TypeMismatchOnReregistration) {
    TopicRegistry reg(16);
    
    reg.registerType("topic", std::type_index(typeid(int)));
    
    bool success = reg.registerType("topic", std::type_index(typeid(std::string)));
    EXPECT_FALSE(success);  // Mismatch
}

TEST_F(ShardedRegistryTest, AddSubscriber) {
    TopicRegistry reg(16);
    
    auto session = std::make_shared<SubscriberSession>(
        1, "topic", [](auto) {}, std::type_index(typeid(int)));
    
    reg.addSubscriber("topic", session);
    
    EXPECT_EQ(reg.subscriberCount("topic"), 1u);
}

TEST_F(ShardedRegistryTest, RemoveSubscriber) {
    TopicRegistry reg(16);
    
    auto session = std::make_shared<SubscriberSession>(
        42, "topic", [](auto) {}, std::type_index(typeid(int)));
    
    reg.addSubscriber("topic", session);
    EXPECT_EQ(reg.subscriberCount("topic"), 1u);
    
    bool removed = reg.removeSubscriber("topic", 42);
    EXPECT_TRUE(removed);
    EXPECT_EQ(reg.subscriberCount("topic"), 0u);
}

TEST_F(ShardedRegistryTest, RetainedMessageStorage) {
    TopicRegistry reg(16);
    
    Envelope env(std::make_shared<const int>(42), std::type_index(typeid(int)), true);
    
    reg.setRetained("config", env);
    
    EXPECT_TRUE(reg.hasRetained("config"));
    
    Envelope retrieved = reg.getRetained("config");
    EXPECT_FALSE(retrieved.empty());
}

TEST_F(ShardedRegistryTest, ClearRetained) {
    TopicRegistry reg(16);
    
    Envelope env(std::make_shared<const int>(42), std::type_index(typeid(int)), true);
    reg.setRetained("config", env);
    
    reg.clearRetained("config");
    
    EXPECT_FALSE(reg.hasRetained("config"));
}

TEST_F(ShardedRegistryTest, ConcurrentTopicCreation) {
    TopicRegistry reg(16);
    
    std::vector<std::thread> threads;
    std::atomic<int> successCount{0};
    
    for (int t = 0; t < 10; ++t) {
        threads.emplace_back([&, t]() {
            for (int i = 0; i < 100; ++i) {
                std::string topic = "topic_" + std::to_string(t * 100 + i);
                if (reg.registerType(topic, std::type_index(typeid(int)))) {
                    ++successCount;
                }
            }
        });
    }
    
    for (auto& thread : threads) {
        thread.join();
    }
    
    EXPECT_EQ(successCount, 1000);
}

TEST_F(ShardedRegistryTest, TotalSubscriberCount) {
    TopicRegistry reg(16);
    
    for (int i = 0; i < 10; ++i) {
        std::string topic = "topic_" + std::to_string(i);
        
        for (int j = 0; j < 3; ++j) {
            auto session = std::make_shared<SubscriberSession>(
                i * 3 + j, topic, [](auto) {}, std::type_index(typeid(int)));
            reg.addSubscriber(topic, session);
        }
    }
    
    EXPECT_EQ(reg.totalSubscriberCount(), 30u);
}
