/**
 * @file bus.hpp
 * @brief Main message bus interface for publish/subscribe operations.
 *
 * This header provides the primary API for the NexusPubSub library.
 * The Bus class supports both singleton and instance-based usage patterns.
 *
 * @copyright Copyright (c) 2024 NexusPubSub Contributors
 * @license MIT License
 */

#pragma once

#include <functional>
#include <memory>
#include <string>
#include <typeindex>

#include "nexus/exceptions.hpp"
#include "nexus/export.hpp"
#include "nexus/options.hpp"
#include "nexus/token.hpp"

namespace nexus {

// Forward declaration
class BusImpl;

/**
 * @class Bus
 * @brief Central message bus for publish/subscribe communication.
 *
 * The Bus is the main entry point for all pub/sub operations. It provides:
 * - Type-safe publish/subscribe with compile-time type checking
 * - Zero-copy message passing via shared_ptr
 * - Retained messages for late subscribers
 * - RAII-based subscription management
 *
 * ## Usage Patterns
 *
 * ### Singleton Pattern (Global Bus)
 * @code
 * auto& bus = nexus::Bus::get();
 * bus.publish<std::string>("topic", std::make_shared<const std::string>("hello"));
 * @endcode
 *
 * ### Instance Pattern (Multiple Buses)
 * @code
 * nexus::Bus bus1(nexus::BusOptions::defaults());
 * nexus::Bus bus2(nexus::BusOptions::high_throughput());
 * // bus1 and bus2 are completely independent
 * @endcode
 *
 * ## Thread Safety
 *
 * All public methods are thread-safe. Multiple threads can publish and
 * subscribe concurrently without external synchronization.
 *
 * ## Memory Model
 *
 * Messages are passed as `std::shared_ptr<const T>` to enable zero-copy
 * delivery to multiple subscribers. The const qualifier ensures subscribers
 * cannot modify the shared data.
 */
class NEXUS_API Bus {
public:
    /**
     * @brief Gets the global singleton Bus instance.
     *
     * This method provides access to a process-wide shared Bus instance.
     * The singleton is created on first access with default options.
     *
     * @return Reference to the global Bus instance.
     *
     * @note Thread-safe. Uses Meyers' singleton pattern (C++11 static local).
     */
    static Bus& get();

    /**
     * @brief Constructs a new Bus with default options.
     */
    Bus();

    /**
     * @brief Constructs a new Bus with custom options.
     * @param options Configuration options for the bus.
     */
    explicit Bus(const BusOptions& options);

    /**
     * @brief Destructor - shuts down the bus gracefully.
     *
     * Waits for all pending callbacks to complete before returning.
     * New publishes during shutdown are silently dropped.
     */
    ~Bus();

    // Non-copyable
    Bus(const Bus&) = delete;
    Bus& operator=(const Bus&) = delete;

    // Move-only
    Bus(Bus&& other) noexcept;
    Bus& operator=(Bus&& other) noexcept;

    /**
     * @brief Publishes a message to a topic.
     *
     * The message is delivered asynchronously to all subscribers.
     * The order of delivery to each subscriber matches the order of publishes.
     *
     * @tparam T The message type.
     * @param topic The topic name to publish to.
     * @param data Shared pointer to the message data.
     * @param retain If true, store this message for late subscribers.
     *
     * @throws InvalidOperationError If the bus has been shut down.
     * @throws TypeMismatchError If the topic was previously used with a different type.
     *
     * @code
     * auto msg = std::make_shared<const std::string>("Hello, World!");
     * bus.publish<std::string>("greetings", msg, true);  // retained
     * @endcode
     */
    template <typename T>
    void publish(const std::string& topic, std::shared_ptr<const T> data, bool retain = false) {
        publishInternal(
            topic, std::static_pointer_cast<const void>(data), std::type_index(typeid(T)), retain);
    }

    /**
     * @brief Subscribes to a topic with a callback.
     *
     * The callback will be invoked asynchronously when messages are published
     * to the topic. Each subscriber has its own "strand" that guarantees
     * sequential callback execution (no concurrent callbacks for the same
     * subscription).
     *
     * @tparam T The expected message type.
     * @param topic The topic name to subscribe to.
     * @param callback Function to call when a message arrives.
     * @return A SubscriptionToken that manages the subscription lifetime.
     *
     * @throws TypeMismatchError If the topic was previously used with a different type.
     * @throws SubscriptionError If the subscription could not be created.
     *
     * @code
     * auto token = bus.subscribe<std::string>("greetings",
     *     [](std::shared_ptr<const std::string> msg) {
     *         std::cout << "Received: " << *msg << std::endl;
     *     });
     * // Keep token alive as long as you want to receive messages
     * @endcode
     */
    template <typename T>
    [[nodiscard]] SubscriptionTokenPtr subscribe(
        const std::string& topic, std::function<void(std::shared_ptr<const T>)> callback) {
        // Wrap the typed callback in a type-erased wrapper
        auto typeErasedCallback = [cb = std::move(callback)](std::shared_ptr<const void> ptr) {
            cb(std::static_pointer_cast<const T>(ptr));
        };

        return subscribeInternal(topic, std::move(typeErasedCallback), std::type_index(typeid(T)));
    }

    /**
     * @brief Gets the number of subscribers for a topic.
     * @param topic The topic name.
     * @return Number of active subscribers.
     */
    [[nodiscard]] std::size_t subscriberCount(const std::string& topic) const;

    /**
     * @brief Checks if a topic has any subscribers.
     * @param topic The topic name.
     * @return true if the topic has at least one subscriber.
     */
    [[nodiscard]] bool hasSubscribers(const std::string& topic) const;

    /**
     * @brief Checks if a topic has a retained message.
     * @param topic The topic name.
     * @return true if a retained message exists for this topic.
     */
    [[nodiscard]] bool hasRetained(const std::string& topic) const;

    /**
     * @brief Clears the retained message for a topic.
     * @param topic The topic name.
     */
    void clearRetained(const std::string& topic);

    /**
     * @brief Clears all retained messages.
     */
    void clearAllRetained();

    /**
     * @brief Gets the number of pending callbacks across all subscribers.
     * @return Total number of queued callbacks.
     */
    [[nodiscard]] std::size_t pendingCount() const;

    /**
     * @brief Checks if the bus is currently shutting down.
     * @return true if shutdown has been initiated.
     */
    [[nodiscard]] bool isShuttingDown() const;

    /**
     * @brief Initiates graceful shutdown.
     *
     * After calling this:
     * - New publishes are silently dropped
     * - New subscriptions throw InvalidOperationError
     * - The destructor will wait for pending callbacks to complete
     */
    void shutdown();

private:
    // Internal type-erased publish method (exported across DLL boundary)
    void publishInternal(const std::string& topic,
                         std::shared_ptr<const void> data,
                         std::type_index type,
                         bool retain);

    // Internal type-erased subscribe method (exported across DLL boundary)
    SubscriptionTokenPtr subscribeInternal(
        const std::string& topic,
        std::function<void(std::shared_ptr<const void>)> callback,
        std::type_index type);

    // PIMPL - hides all implementation details from the DLL interface
    std::shared_ptr<BusImpl> pImpl_;
};

}  // namespace nexus
