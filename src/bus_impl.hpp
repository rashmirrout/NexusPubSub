/**
 * @file bus_impl.hpp
 * @brief Internal implementation of the Bus class.
 *
 * This is the PIMPL (Pointer to Implementation) class that contains
 * all the actual logic, hidden from the DLL interface.
 *
 * @copyright Copyright (c) 2024 NexusPubSub Contributors
 * @license MIT License
 */

#pragma once

#include <atomic>
#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <typeindex>

#include "nexus/exceptions.hpp"
#include "nexus/options.hpp"
#include "nexus/token.hpp"

#include "subscriber_session.hpp"
#include "thread_pool.hpp"
#include "topic_registry.hpp"

namespace nexus {

/**
 * @class BusImpl
 * @brief Internal implementation of the message bus.
 *
 * This class is hidden from the public interface via PIMPL. It contains:
 * - The topic registry (sharded for scalability)
 * - The thread pool (for async callback execution)
 * - ID generation for subscriptions
 * - Shutdown coordination
 */
class BusImpl : public std::enable_shared_from_this<BusImpl> {
public:
    using TypeErasedCallback = std::function<void(std::shared_ptr<const void>)>;

    /**
     * @brief Constructs the implementation with options.
     * @param options Configuration options.
     */
    explicit BusImpl(const BusOptions& options);

    /**
     * @brief Destructor - ensures graceful shutdown.
     */
    ~BusImpl();

    // Non-copyable, non-movable
    BusImpl(const BusImpl&) = delete;
    BusImpl& operator=(const BusImpl&) = delete;
    BusImpl(BusImpl&&) = delete;
    BusImpl& operator=(BusImpl&&) = delete;

    /**
     * @brief Publishes a type-erased message.
     */
    void publish(const std::string& topic,
                 std::shared_ptr<const void> data,
                 std::type_index type,
                 bool retain);

    /**
     * @brief Creates a subscription and returns a token.
     */
    std::shared_ptr<SubscriptionToken> subscribe(const std::string& topic,
                                                  TypeErasedCallback callback,
                                                  std::type_index type);

    /**
     * @brief Unsubscribes by ID.
     */
    void unsubscribe(const std::string& topic, std::uint64_t subscriptionId);

    /**
     * @brief Gets subscriber count for a topic.
     */
    std::size_t subscriberCount(const std::string& topic) const;

    /**
     * @brief Checks if topic has subscribers.
     */
    bool hasSubscribers(const std::string& topic) const;

    /**
     * @brief Checks if topic has retained message.
     */
    bool hasRetained(const std::string& topic) const;

    /**
     * @brief Clears retained message for a topic.
     */
    void clearRetained(const std::string& topic);

    /**
     * @brief Clears all retained messages.
     */
    void clearAllRetained();

    /**
     * @brief Gets total pending callbacks.
     */
    std::size_t pendingCount() const;

    /**
     * @brief Checks if shutting down.
     */
    bool isShuttingDown() const;

    /**
     * @brief Initiates shutdown.
     */
    void shutdown();

private:
    /**
     * @brief Generates a unique subscription ID.
     */
    std::uint64_t generateId();

    /**
     * @brief Schedules a session for processing.
     */
    void scheduleSession(internal::SubscriberSessionPtr session);

    BusOptions options_;
    internal::TopicRegistry registry_;
    internal::ThreadPool threadPool_;

    std::atomic<std::uint64_t> nextId_{1};
    std::atomic<bool> shuttingDown_{false};
};

}  // namespace nexus
