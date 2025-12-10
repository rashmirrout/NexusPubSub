/**
 * @file test_bus_construction.cpp
 * @brief Unit tests for Bus construction, singleton, and destruction.
 *
 * Tests:
 * - Default construction
 * - Options-based construction
 * - Singleton pattern
 * - Move semantics
 * - Destruction order
 *
 * Coverage Target: Bus constructors, destructor, get()
 */

#include <nexus/nexus.hpp>

#include <gtest/gtest.h>

using namespace nexus;

class BusConstructionTest : public ::testing::Test {
protected:
    void SetUp() override {
        // Each test gets a fresh environment
    }

    void TearDown() override {
        // Cleanup if needed
    }
};

// ----------------------------------------------------------------------------
// Default Construction
// ----------------------------------------------------------------------------

TEST_F(BusConstructionTest, DefaultConstruction) {
    Bus bus;
    
    EXPECT_FALSE(bus.isShuttingDown());
    EXPECT_EQ(bus.pendingCount(), 0u);
}

TEST_F(BusConstructionTest, ConstructionWithDefaultOptions) {
    BusOptions options = BusOptions::defaults();
    Bus bus(options);
    
    EXPECT_FALSE(bus.isShuttingDown());
    EXPECT_EQ(bus.pendingCount(), 0u);
}

// ----------------------------------------------------------------------------
// Options-based Construction
// ----------------------------------------------------------------------------

TEST_F(BusConstructionTest, ConstructionWithCustomOptions) {
    BusOptions options;
    options.thread_count = 2;
    options.shard_count = 4;
    options.enable_retained = false;
    
    Bus bus(options);
    
    EXPECT_FALSE(bus.isShuttingDown());
}

TEST_F(BusConstructionTest, HighThroughputOptions) {
    BusOptions options = BusOptions::high_throughput();
    Bus bus(options);
    
    EXPECT_FALSE(bus.isShuttingDown());
}

TEST_F(BusConstructionTest, LowLatencyOptions) {
    BusOptions options = BusOptions::low_latency();
    Bus bus(options);
    
    EXPECT_FALSE(bus.isShuttingDown());
}

TEST_F(BusConstructionTest, SingleThreadedOptions) {
    BusOptions options = BusOptions::single_threaded();
    Bus bus(options);
    
    EXPECT_FALSE(bus.isShuttingDown());
}

// ----------------------------------------------------------------------------
// Singleton Pattern
// ----------------------------------------------------------------------------

TEST_F(BusConstructionTest, SingletonReturnsConsistentInstance) {
    Bus& bus1 = Bus::get();
    Bus& bus2 = Bus::get();
    
    // Same instance
    EXPECT_EQ(&bus1, &bus2);
}

TEST_F(BusConstructionTest, SingletonIsNotShutDown) {
    Bus& bus = Bus::get();
    EXPECT_FALSE(bus.isShuttingDown());
}

TEST_F(BusConstructionTest, SingletonCanPublishAndSubscribe) {
    Bus& bus = Bus::get();
    
    bool received = false;
    auto token = bus.subscribe<int>("test_topic", [&](auto msg) {
        received = true;
        EXPECT_EQ(*msg, 42);
    });
    
    bus.publish<int>("test_topic", std::make_shared<const int>(42));
    
    // Give time for async delivery
    std::this_thread::sleep_for(std::chrono::milliseconds(100));
    
    EXPECT_TRUE(received);
}

// ----------------------------------------------------------------------------
// Move Semantics
// ----------------------------------------------------------------------------

TEST_F(BusConstructionTest, MoveConstruction) {
    Bus bus1;
    bus1.publish<int>("topic", std::make_shared<const int>(1));
    
    Bus bus2(std::move(bus1));
    
    // bus2 should be functional
    EXPECT_FALSE(bus2.isShuttingDown());
    
    // bus1 should be in a valid but moved-from state
    // (cannot publish, but shouldn't crash)
}

TEST_F(BusConstructionTest, MoveAssignment) {
    Bus bus1;
    bus1.publish<int>("topic", std::make_shared<const int>(1));
    
    Bus bus2;
    bus2 = std::move(bus1);
    
    // bus2 should be functional
    EXPECT_FALSE(bus2.isShuttingDown());
}

// ----------------------------------------------------------------------------
// Destruction
// ----------------------------------------------------------------------------

TEST_F(BusConstructionTest, DestructionShutsDownGracefully) {
    {
        Bus bus;
        bool received = false;
        
        auto token = bus.subscribe<int>("topic", [&](auto msg) {
            received = true;
        });
        
        bus.publish<int>("topic", std::make_shared<const int>(1));
        
        // Bus destructor should wait for pending callbacks
    }
    // If we get here without hanging, destruction was graceful
    SUCCEED();
}

TEST_F(BusConstructionTest, MultipleInstancesIndependent) {
    Bus bus1;
    Bus bus2;
    
    bool received1 = false;
    bool received2 = false;
    
    auto token1 = bus1.subscribe<int>("topic", [&](auto msg) {
        received1 = true;
    });
    
    auto token2 = bus2.subscribe<int>("topic", [&](auto msg) {
        received2 = true;
    });
    
    // Publish to bus1 should not affect bus2
    bus1.publish<int>("topic", std::make_shared<const int>(1));
    
    std::this_thread::sleep_for(std::chrono::milliseconds(100));
    
    EXPECT_TRUE(received1);
    EXPECT_FALSE(received2);  // bus2 subscriber should not receive
}

// ----------------------------------------------------------------------------
// Edge Cases
// ----------------------------------------------------------------------------

TEST_F(BusConstructionTest, ZeroThreadCountClamped) {
    BusOptions options;
    options.thread_count = 0;  // Invalid, should be clamped to 1
    
    // Should not crash
    Bus bus(options);
    EXPECT_FALSE(bus.isShuttingDown());
}

TEST_F(BusConstructionTest, LargeThreadCount) {
    BusOptions options;
    options.thread_count = 100;  // Large but valid
    
    // Should not crash
    Bus bus(options);
    EXPECT_FALSE(bus.isShuttingDown());
}

TEST_F(BusConstructionTest, OddShardCount) {
    BusOptions options;
    options.shard_count = 7;  // Not a power of 2, should round up to 8
    
    // Should not crash
    Bus bus(options);
    EXPECT_FALSE(bus.isShuttingDown());
}
