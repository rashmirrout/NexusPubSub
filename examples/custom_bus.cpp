/**
 * @file custom_bus.cpp
 * @brief Example demonstrating custom Bus instances with different configurations.
 *
 * This example shows:
 * - Creating independent Bus instances
 * - Configuring thread pool and shard count
 * - Using different buses for different purposes
 * - Performance tuning via BusOptions
 */

#include <nexus/nexus.hpp>

#include <chrono>
#include <iostream>
#include <memory>
#include <string>
#include <thread>

using namespace nexus;

void demonstrateHighThroughput() {
    std::cout << "\n=== High-Throughput Bus Configuration ===\n";

    // Create a bus optimized for throughput
    BusOptions options = BusOptions::high_throughput();
    Bus bus(options);

    std::atomic<int> messageCount{0};

    auto token = bus.subscribe<int>("data_stream", [&](auto msg) {
        ++messageCount;
    });

    auto start = std::chrono::steady_clock::now();

    // Publish many messages
    for (int i = 0; i < 10000; ++i) {
        bus.publish<int>("data_stream", std::make_shared<const int>(i));
    }

    std::this_thread::sleep_for(std::chrono::seconds(2));

    auto end = std::chrono::steady_clock::now();
    auto duration = std::chrono::duration_cast<std::chrono::milliseconds>(end - start);

    std::cout << "Published 10000 messages\n";
    std::cout << "Received: " << messageCount << " messages\n";
    std::cout << "Duration: " << duration.count() << "ms\n";
    std::cout << "Throughput: " << (messageCount * 1000 / duration.count()) << " msg/s\n";
}

void demonstrateLowLatency() {
    std::cout << "\n=== Low-Latency Bus Configuration ===\n";

    BusOptions options = BusOptions::low_latency();
    Bus bus(options);

    auto token = bus.subscribe<std::string>("commands", [](auto msg) {
        auto now = std::chrono::steady_clock::now();
        // In real code, you'd compare with message timestamp
        std::cout << "Command received: " << *msg << "\n";
    });

    // Commands should be delivered quickly
    bus.publish<std::string>("commands",
        std::make_shared<const std::string>("START_MOTOR"));
    bus.publish<std::string>("commands",
        std::make_shared<const std::string>("SET_SPEED_100"));
    bus.publish<std::string>("commands",
        std::make_shared<const std::string>("STOP_MOTOR"));

    std::this_thread::sleep_for(std::chrono::milliseconds(100));
}

void demonstrateSingleThreaded() {
    std::cout << "\n=== Single-Threaded Bus (Deterministic Testing) ===\n";

    BusOptions options = BusOptions::single_threaded();
    Bus bus(options);

    std::vector<int> receivedOrder;

    auto token = bus.subscribe<int>("sequence", [&](auto msg) {
        receivedOrder.push_back(*msg);
    });

    // In single-threaded mode, delivery order is strictly deterministic
    for (int i = 1; i <= 10; ++i) {
        bus.publish<int>("sequence", std::make_shared<const int>(i));
    }

    std::this_thread::sleep_for(std::chrono::milliseconds(200));

    std::cout << "Received sequence: ";
    for (int val : receivedOrder) {
        std::cout << val << " ";
    }
    std::cout << "\n";
}

void demonstrateCustomOptions() {
    std::cout << "\n=== Custom Bus Configuration ===\n";

    BusOptions options;
    options.thread_count = 2;           // Only 2 worker threads
    options.shard_count = 4;            // 4 topic shards
    options.enable_retained = false;    // Disable retained messages
    options.max_queue_depth = 100;      // Limit queue depth

    Bus bus(options);

    std::cout << "Created custom bus with:\n";
    std::cout << "  - 2 worker threads\n";
    std::cout << "  - 4 topic shards\n";
    std::cout << "  - Retained messages disabled\n";
    std::cout << "  - Max queue depth: 100\n\n";

    auto token = bus.subscribe<std::string>("events", [](auto msg) {
        std::cout << "Event: " << *msg << "\n";
    });

    bus.publish<std::string>("events",
        std::make_shared<const std::string>("Custom bus event"));

    // This won't be stored (retained disabled)
    bus.publish<std::string>("config",
        std::make_shared<const std::string>("config_value"), true);

    std::this_thread::sleep_for(std::chrono::milliseconds(100));

    // Late subscriber won't receive retained message
    auto lateToken = bus.subscribe<std::string>("config", [](auto msg) {
        std::cout << "Late subscriber received config: " << *msg << "\n";
    });

    std::this_thread::sleep_for(std::chrono::milliseconds(100));
    std::cout << "(No config received - retained messages disabled)\n";
}

void demonstrateIndependentBuses() {
    std::cout << "\n=== Independent Bus Instances ===\n";

    Bus bus1;
    Bus bus2;

    std::cout << "Created two independent buses\n";

    bool bus1Received = false;
    bool bus2Received = false;

    auto token1 = bus1.subscribe<int>("topic", [&](auto msg) {
        bus1Received = true;
        std::cout << "Bus1 received: " << *msg << "\n";
    });

    auto token2 = bus2.subscribe<int>("topic", [&](auto msg) {
        bus2Received = true;
        std::cout << "Bus2 received: " << *msg << "\n";
    });

    // Publish only to bus1
    std::cout << "Publishing to bus1 only...\n";
    bus1.publish<int>("topic", std::make_shared<const int>(42));

    std::this_thread::sleep_for(std::chrono::milliseconds(100));

    std::cout << "Bus1 received: " << (bus1Received ? "YES" : "NO") << "\n";
    std::cout << "Bus2 received: " << (bus2Received ? "YES" : "NO") << "\n";
    std::cout << "(Buses are completely isolated)\n";
}

int main() {
    std::cout << "=== NexusPubSub Custom Bus Configuration Examples ===\n";

    try {
        demonstrateHighThroughput();
        demonstrateLowLatency();
        demonstrateSingleThreaded();
        demonstrateCustomOptions();
        demonstrateIndependentBuses();

        std::cout << "\n=== All Examples Complete ===\n";
        return 0;

    } catch (const nexus::NexusException& e) {
        std::cerr << "NexusPubSub error: " << e.what() << "\n";
        return 1;
    } catch (const std::exception& e) {
        std::cerr << "Error: " << e.what() << "\n";
        return 1;
    }
}
