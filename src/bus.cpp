/**
 * @file bus.cpp
 * @brief Implementation of the public Bus class.
 *
 * This file implements the public interface by delegating to BusImpl.
 *
 * @copyright Copyright (c) 2024 NexusPubSub Contributors
 * @license MIT License
 */

#include "nexus/bus.hpp"

#include "bus_impl.hpp"

namespace nexus {

// Singleton instance
Bus& Bus::get() {
    static Bus instance;
    return instance;
}

Bus::Bus()
    : pImpl_(std::make_shared<BusImpl>(BusOptions::defaults())) {}

Bus::Bus(const BusOptions& options)
    : pImpl_(std::make_shared<BusImpl>(options)) {}

Bus::~Bus() = default;

Bus::Bus(Bus&& other) noexcept = default;

Bus& Bus::operator=(Bus&& other) noexcept = default;

void Bus::publishInternal(const std::string& topic,
                          std::shared_ptr<const void> data,
                          std::type_index type,
                          bool retain) {
    if (pImpl_) {
        pImpl_->publish(topic, std::move(data), type, retain);
    }
}

SubscriptionTokenPtr Bus::subscribeInternal(
    const std::string& topic,
    std::function<void(std::shared_ptr<const void>)> callback,
    std::type_index type) {
    if (!pImpl_) {
        throw InvalidOperationError("Bus has been moved from");
    }
    return pImpl_->subscribe(topic, std::move(callback), type);
}

std::size_t Bus::subscriberCount(const std::string& topic) const {
    return pImpl_ ? pImpl_->subscriberCount(topic) : 0;
}

bool Bus::hasSubscribers(const std::string& topic) const {
    return pImpl_ ? pImpl_->hasSubscribers(topic) : false;
}

bool Bus::hasRetained(const std::string& topic) const {
    return pImpl_ ? pImpl_->hasRetained(topic) : false;
}

void Bus::clearRetained(const std::string& topic) {
    if (pImpl_) {
        pImpl_->clearRetained(topic);
    }
}

void Bus::clearAllRetained() {
    if (pImpl_) {
        pImpl_->clearAllRetained();
    }
}

std::size_t Bus::pendingCount() const {
    return pImpl_ ? pImpl_->pendingCount() : 0;
}

bool Bus::isShuttingDown() const {
    return pImpl_ ? pImpl_->isShuttingDown() : true;
}

void Bus::shutdown() {
    if (pImpl_) {
        pImpl_->shutdown();
    }
}

}  // namespace nexus
