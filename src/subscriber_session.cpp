/**
 * @file subscriber_session.cpp
 * @brief Implementation of SubscriberSession.
 *
 * @copyright Copyright (c) 2024 NexusPubSub Contributors
 * @license MIT License
 */

#include "subscriber_session.hpp"

#include <utility>

namespace nexus {
namespace internal {

SubscriberSession::SubscriberSession(std::uint64_t id,
                                     std::string topic,
                                     Callback callback,
                                     std::type_index expectedType)
    : id_(id)
    , topic_(std::move(topic))
    , callback_(std::move(callback))
    , expectedType_(expectedType) {}

SubscriberSession::~SubscriberSession() {
    // Ensure we're not busy when destroyed
    cancel();
}

bool SubscriberSession::enqueue(const Envelope& envelope) {
    {
        std::lock_guard<std::mutex> lock(queueMutex_);
        queue_.push(envelope);
    }

    // Try to acquire the busy flag
    // If we succeed, caller should schedule us
    return tryAcquire();
}

bool SubscriberSession::processAll() {
    if (cancelled_.load(std::memory_order_acquire)) {
        // Drain queue without invoking callbacks
        std::lock_guard<std::mutex> lock(queueMutex_);
        while (!queue_.empty()) {
            queue_.pop();
        }
        release();
        return false;
    }

    // Process messages one at a time
    while (true) {
        Envelope envelope;
        {
            std::lock_guard<std::mutex> lock(queueMutex_);
            if (queue_.empty()) {
                break;
            }
            envelope = std::move(queue_.front());
            queue_.pop();
        }

        // Check if cancelled between iterations
        if (cancelled_.load(std::memory_order_acquire)) {
            break;
        }

        // Invoke callback outside the lock
        if (callback_ && envelope.payload) {
            try {
                callback_(envelope.payload);
            } catch (...) {
                // Swallow exceptions from user callbacks
                // In a real system, we might log this
            }
        }
    }

    // Release the busy flag
    release();

    // Check if more messages arrived while we were processing
    std::lock_guard<std::mutex> lock(queueMutex_);
    return !queue_.empty();
}

bool SubscriberSession::tryAcquire() {
    bool expected = false;
    return isBusy_.compare_exchange_strong(expected, true, std::memory_order_acq_rel);
}

void SubscriberSession::release() {
    isBusy_.store(false, std::memory_order_release);
}

std::size_t SubscriberSession::pendingCount() const {
    std::lock_guard<std::mutex> lock(queueMutex_);
    return queue_.size();
}

void SubscriberSession::cancel() {
    cancelled_.store(true, std::memory_order_release);
}

}  // namespace internal
}  // namespace nexus
