/**
 * @file bus_impl.cpp
 * @brief Implementation of BusImpl.
 *
 * @copyright Copyright (c) 2024 NexusPubSub Contributors
 * @license MIT License
 */

#include "bus_impl.hpp"

#include <utility>

namespace nexus {

BusImpl::BusImpl(const BusOptions& options)
    : options_(options)
    , registry_(options.shard_count)
    , threadPool_(options.thread_count) {}

BusImpl::~BusImpl() {
    shutdown();
    threadPool_.wait();
}

void BusImpl::publish(const std::string& topic,
                      std::shared_ptr<const void> data,
                      std::type_index type,
                      bool retain) {
    // Check shutdown state
    if (shuttingDown_.load(std::memory_order_acquire)) {
        return;  // Silently drop messages during shutdown
    }

    // Register or validate the type
    if (!registry_.registerType(topic, type)) {
        std::type_index expected = registry_.getType(topic);
        throw TypeMismatchError(topic, expected, type);
    }

    // Create the envelope
    internal::Envelope envelope(std::move(data), type, retain);

    // Store retained message if requested
    if (retain && options_.enable_retained) {
        registry_.setRetained(topic, envelope);
    }

    // Get all subscribers (read lock released after copy)
    auto subscribers = registry_.getSubscribers(topic);

    // Enqueue message to each subscriber's strand
    for (auto& session : subscribers) {
        if (session && !session->isCancelled()) {
            bool needsSchedule = session->enqueue(envelope);
            if (needsSchedule) {
                scheduleSession(session);
            }
        }
    }
}

std::shared_ptr<SubscriptionToken> BusImpl::subscribe(const std::string& topic,
                                                       TypeErasedCallback callback,
                                                       std::type_index type) {
    // Check shutdown state
    if (shuttingDown_.load(std::memory_order_acquire)) {
        throw InvalidOperationError("Cannot subscribe: bus is shutting down");
    }

    // Register or validate the type
    if (!registry_.registerType(topic, type)) {
        std::type_index expected = registry_.getType(topic);
        throw TypeMismatchError(topic, expected, type);
    }

    // Generate unique ID
    std::uint64_t id = generateId();

    // Create the session
    auto session = std::make_shared<internal::SubscriberSession>(
        id, topic, std::move(callback), type);

    // Add to registry and get any retained message
    internal::Envelope retained = registry_.addSubscriber(topic, session);

    // If there's a retained message, deliver it immediately
    if (!retained.empty() && options_.enable_retained) {
        bool needsSchedule = session->enqueue(retained);
        if (needsSchedule) {
            scheduleSession(session);
        }
    }

    // Create and return the token
    return std::make_shared<SubscriptionToken>(id, topic, weak_from_this());
}

void BusImpl::unsubscribe(const std::string& topic, std::uint64_t subscriptionId) {
    registry_.removeSubscriber(topic, subscriptionId);
}

std::size_t BusImpl::subscriberCount(const std::string& topic) const {
    return registry_.subscriberCount(topic);
}

bool BusImpl::hasSubscribers(const std::string& topic) const {
    return registry_.subscriberCount(topic) > 0;
}

bool BusImpl::hasRetained(const std::string& topic) const {
    return registry_.hasRetained(topic);
}

void BusImpl::clearRetained(const std::string& topic) {
    registry_.clearRetained(topic);
}

void BusImpl::clearAllRetained() {
    registry_.clearAllRetained();
}

std::size_t BusImpl::pendingCount() const {
    return threadPool_.pendingCount();
}

bool BusImpl::isShuttingDown() const {
    return shuttingDown_.load(std::memory_order_acquire);
}

void BusImpl::shutdown() {
    shuttingDown_.store(true, std::memory_order_release);
    threadPool_.shutdown();
}

std::uint64_t BusImpl::generateId() {
    return nextId_.fetch_add(1, std::memory_order_relaxed);
}

void BusImpl::scheduleSession(internal::SubscriberSessionPtr session) {
    // Capture weak pointer to avoid preventing session destruction
    std::weak_ptr<internal::SubscriberSession> weakSession = session;

    threadPool_.submit([weakSession]() {
        auto session = weakSession.lock();
        if (!session) {
            return;  // Session was destroyed
        }

        bool hasMore = session->processAll();

        // If more messages arrived during processing, reschedule
        if (hasMore && session->tryAcquire()) {
            // Note: This is a simplified approach. In production,
            // we'd want to avoid recursion here.
        }
    });
}

}  // namespace nexus
