/**
 * @file subscriber_session.hpp
 * @brief Internal subscriber session with strand-based ordering.
 *
 * Each subscriber gets a dedicated session that ensures sequential
 * processing of messages (the "Strand" pattern).
 *
 * @copyright Copyright (c) 2024 NexusPubSub Contributors
 * @license MIT License
 */

#pragma once

#include <atomic>
#include <cstdint>
#include <functional>
#include <memory>
#include <mutex>
#include <queue>
#include <string>
#include <typeindex>

#include "envelope.hpp"

namespace nexus {
namespace internal {

/**
 * @class SubscriberSession
 * @brief Manages a single subscription with strand-ordered message delivery.
 *
 * Key features:
 * - Per-subscriber message queue
 * - Atomic "is_busy" flag for strand semantics
 * - Type information for safety checks
 *
 * The Strand Pattern:
 * When a message arrives:
 * 1. Push to the session's queue
 * 2. Check is_busy flag (atomic compare-exchange)
 * 3. If was false -> schedule this session on thread pool
 * 4. If was true -> do nothing (already scheduled)
 *
 * When thread pool picks up the session:
 * 1. Process ALL messages in the queue
 * 2. Set is_busy = false
 * 3. If queue is not empty, schedule again (prevents race)
 */
class SubscriberSession : public std::enable_shared_from_this<SubscriberSession> {
public:
    using Callback = std::function<void(std::shared_ptr<const void>)>;

    /**
     * @brief Constructs a new subscriber session.
     * @param id Unique identifier for this subscription.
     * @param topic The topic this session is subscribed to.
     * @param callback The user's callback function.
     * @param expectedType The expected message type.
     */
    SubscriberSession(std::uint64_t id,
                      std::string topic,
                      Callback callback,
                      std::type_index expectedType);

    ~SubscriberSession();

    // Non-copyable, non-movable
    SubscriberSession(const SubscriberSession&) = delete;
    SubscriberSession& operator=(const SubscriberSession&) = delete;
    SubscriberSession(SubscriberSession&&) = delete;
    SubscriberSession& operator=(SubscriberSession&&) = delete;

    /**
     * @brief Gets the subscription ID.
     */
    [[nodiscard]] std::uint64_t id() const noexcept { return id_; }

    /**
     * @brief Gets the topic name.
     */
    [[nodiscard]] const std::string& topic() const noexcept { return topic_; }

    /**
     * @brief Gets the expected type for this subscription.
     */
    [[nodiscard]] std::type_index expectedType() const noexcept { return expectedType_; }

    /**
     * @brief Enqueues a message for delivery.
     * @param envelope The message envelope.
     * @return true if this session needs to be scheduled (was idle).
     */
    bool enqueue(const Envelope& envelope);

    /**
     * @brief Processes all pending messages.
     *
     * Called by the thread pool worker. Processes messages in FIFO order.
     * After processing, clears the busy flag.
     *
     * @return true if there are more messages (caller should reschedule).
     */
    bool processAll();

    /**
     * @brief Tries to acquire processing rights.
     * @return true if this call acquired the busy flag.
     */
    bool tryAcquire();

    /**
     * @brief Releases processing rights.
     */
    void release();

    /**
     * @brief Checks if the session is currently processing.
     */
    [[nodiscard]] bool isBusy() const noexcept {
        return isBusy_.load(std::memory_order_acquire);
    }

    /**
     * @brief Gets the number of pending messages.
     */
    [[nodiscard]] std::size_t pendingCount() const;

    /**
     * @brief Marks this session as cancelled.
     *
     * After calling this, pending messages will be drained without
     * invoking the callback.
     */
    void cancel();

    /**
     * @brief Checks if the session has been cancelled.
     */
    [[nodiscard]] bool isCancelled() const noexcept {
        return cancelled_.load(std::memory_order_acquire);
    }

private:
    const std::uint64_t id_;
    const std::string topic_;
    const Callback callback_;
    const std::type_index expectedType_;

    mutable std::mutex queueMutex_;
    std::queue<Envelope> queue_;

    std::atomic<bool> isBusy_{false};
    std::atomic<bool> cancelled_{false};
};

using SubscriberSessionPtr = std::shared_ptr<SubscriberSession>;
using SubscriberSessionWeakPtr = std::weak_ptr<SubscriberSession>;

}  // namespace internal
}  // namespace nexus
