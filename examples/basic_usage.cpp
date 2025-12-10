/**
 * @file basic_usage.cpp
 * @brief Basic example demonstrating NexusPubSub singleton usage.
 *
 * This example shows:
 * - Using the global Bus singleton
 * - Publishing and subscribing to typed messages
 * - RAII-based subscription management
 * - Retained messages for configuration
 */

#include <nexus/nexus.hpp>

#include <chrono>
#include <iostream>
#include <memory>
#include <string>
#include <thread>

using namespace nexus;

// Example: Sensor data structure
struct SensorData {
    int sensorId;
    double temperature;
    double humidity;
    std::chrono::system_clock::time_point timestamp;
};

// Example: Configuration structure
struct AppConfig {
    std::string mode;
    int refreshRate;
    bool debugEnabled;
};

int main() {
    std::cout << "=== NexusPubSub Basic Usage Example ===\n\n";

    // Get the global Bus singleton
    auto& bus = Bus::get();

    // ========================================================================
    // Example 1: Simple String Messages
    // ========================================================================
    std::cout << "Example 1: Simple messaging\n";
    std::cout << "----------------------------\n";

    auto greetingToken = bus.subscribe<std::string>("greetings",
        [](std::shared_ptr<const std::string> msg) {
            std::cout << "  Received greeting: " << *msg << "\n";
        });

    bus.publish<std::string>("greetings",
        std::make_shared<const std::string>("Hello, NexusPubSub!"));

    std::this_thread::sleep_for(std::chrono::milliseconds(100));

    // ========================================================================
    // Example 2: Multiple Subscribers
    // ========================================================================
    std::cout << "\nExample 2: Multiple subscribers\n";
    std::cout << "--------------------------------\n";

    auto logger1 = bus.subscribe<int>("sensor_readings",
        [](std::shared_ptr<const int> value) {
            std::cout << "  Logger 1 recorded: " << *value << "\n";
        });

    auto logger2 = bus.subscribe<int>("sensor_readings",
        [](std::shared_ptr<const int> value) {
            std::cout << "  Logger 2 recorded: " << *value << "\n";
        });

    auto analyzer = bus.subscribe<int>("sensor_readings",
        [](std::shared_ptr<const int> value) {
            if (*value > 75) {
                std::cout << "  Analyzer: WARNING - High value detected!\n";
            }
        });

    bus.publish<int>("sensor_readings", std::make_shared<const int>(42));
    bus.publish<int>("sensor_readings", std::make_shared<const int>(85));

    std::this_thread::sleep_for(std::chrono::milliseconds(100));

    // ========================================================================
    // Example 3: Struct Messages
    // ========================================================================
    std::cout << "\nExample 3: Complex data structures\n";
    std::cout << "-----------------------------------\n";

    auto sensorToken = bus.subscribe<SensorData>("sensor_data",
        [](std::shared_ptr<const SensorData> data) {
            std::cout << "  Sensor " << data->sensorId << ": "
                      << "Temp=" << data->temperature << "°C, "
                      << "Humidity=" << data->humidity << "%\n";
        });

    SensorData reading{
        .sensorId = 101,
        .temperature = 22.5,
        .humidity = 65.0,
        .timestamp = std::chrono::system_clock::now()
    };

    bus.publish<SensorData>("sensor_data", std::make_shared<const SensorData>(reading));

    std::this_thread::sleep_for(std::chrono::milliseconds(100));

    // ========================================================================
    // Example 4: Retained Messages (Configuration)
    // ========================================================================
    std::cout << "\nExample 4: Retained messages\n";
    std::cout << "----------------------------\n";

    // Publish configuration with retain=true
    AppConfig config{"production", 60, false};
    bus.publish<AppConfig>("app_config", 
        std::make_shared<const AppConfig>(config), true);

    std::cout << "  Configuration published (retained)\n";

    // Late subscriber receives the retained message immediately
    auto configToken = bus.subscribe<AppConfig>("app_config",
        [](std::shared_ptr<const AppConfig> cfg) {
            std::cout << "  Late subscriber received config:\n";
            std::cout << "    Mode: " << cfg->mode << "\n";
            std::cout << "    Refresh rate: " << cfg->refreshRate << "s\n";
            std::cout << "    Debug: " << (cfg->debugEnabled ? "ON" : "OFF") << "\n";
        });

    std::this_thread::sleep_for(std::chrono::milliseconds(100));

    // ========================================================================
    // Example 5: RAII Unsubscription
    // ========================================================================
    std::cout << "\nExample 5: RAII unsubscription\n";
    std::cout << "-------------------------------\n";

    {
        auto tempToken = bus.subscribe<std::string>("temp_topic",
            [](auto msg) {
                std::cout << "  Temporary subscriber received: " << *msg << "\n";
            });

        bus.publish<std::string>("temp_topic",
            std::make_shared<const std::string>("Message 1"));
        std::this_thread::sleep_for(std::chrono::milliseconds(50));

        std::cout << "  Subscribers before scope exit: " 
                  << bus.subscriberCount("temp_topic") << "\n";
    }  // tempToken destroyed here, automatically unsubscribes

    std::cout << "  Subscribers after scope exit: " 
              << bus.subscriberCount("temp_topic") << "\n";

    bus.publish<std::string>("temp_topic",
        std::make_shared<const std::string>("Message 2"));
    std::this_thread::sleep_for(std::chrono::milliseconds(50));
    std::cout << "  (No output - subscriber is gone)\n";

    // ========================================================================
    // Example 6: Topic Isolation
    // ========================================================================
    std::cout << "\nExample 6: Topic isolation\n";
    std::cout << "--------------------------\n";

    auto errorsToken = bus.subscribe<std::string>("errors",
        [](auto msg) {
            std::cerr << "  ERROR: " << *msg << "\n";
        });

    auto warningsToken = bus.subscribe<std::string>("warnings",
        [](auto msg) {
            std::cout << "  WARNING: " << *msg << "\n";
        });

    bus.publish<std::string>("errors",
        std::make_shared<const std::string>("Critical failure"));
    bus.publish<std::string>("warnings",
        std::make_shared<const std::string>("Low disk space"));

    std::this_thread::sleep_for(std::chrono::milliseconds(100));

    // ========================================================================
    // Cleanup
    // ========================================================================
    std::cout << "\n=== Example Complete ===\n";
    std::cout << "All tokens will be automatically destroyed on exit.\n";

    return 0;
}
