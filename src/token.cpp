/**
 * @file token.cpp
 * @brief Implementation of SubscriptionToken.
 *
 * @copyright Copyright (c) 2024 NexusPubSub Contributors
 * @license MIT License
 */

#include "nexus/token.hpp"

#include "bus_impl.hpp"
#include "token_impl.hpp"

namespace nexus {

namespace {
// Empty string for invalid tokens
const std::string kEmptyString;
}  // namespace

SubscriptionToken::SubscriptionToken() noexcept
    : pImpl_(std::make_unique<Impl>()) {}

SubscriptionToken::SubscriptionToken(std::uint64_t id,
                                     const std::string& topic,
                                     std::weak_ptr<BusImpl> bus)
    : pImpl_(std::make_unique<Impl>(id, topic, std::move(bus))) {}

SubscriptionToken::~SubscriptionToken() {
    if (pImpl_ && pImpl_->valid()) {
        unsubscribe();
    }
}

SubscriptionToken::SubscriptionToken(SubscriptionToken&& other) noexcept
    : pImpl_(std::move(other.pImpl_)) {
    // Create an empty impl for the moved-from object
    other.pImpl_ = std::make_unique<Impl>();
}

SubscriptionToken& SubscriptionToken::operator=(SubscriptionToken&& other) noexcept {
    if (this != &other) {
        // Unsubscribe from current subscription
        if (pImpl_ && pImpl_->valid()) {
            unsubscribe();
        }

        pImpl_ = std::move(other.pImpl_);
        other.pImpl_ = std::make_unique<Impl>();
    }
    return *this;
}

bool SubscriptionToken::valid() const noexcept {
    return pImpl_ && pImpl_->valid();
}

std::uint64_t SubscriptionToken::id() const noexcept {
    return pImpl_ ? pImpl_->id() : 0;
}

const std::string& SubscriptionToken::topic() const noexcept {
    return pImpl_ ? pImpl_->topic() : kEmptyString;
}

void SubscriptionToken::unsubscribe() {
    if (!pImpl_ || !pImpl_->valid()) {
        return;
    }

    auto bus = pImpl_->bus().lock();
    if (bus) {
        bus->unsubscribe(pImpl_->topic(), pImpl_->id());
    }

    pImpl_->invalidate();
}

void SubscriptionToken::release() noexcept {
    if (pImpl_) {
        pImpl_->invalidate();
    }
}

}  // namespace nexus
