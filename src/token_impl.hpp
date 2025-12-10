/**
 * @file token_impl.hpp
 * @brief Internal implementation details for SubscriptionToken.
 *
 * @copyright Copyright (c) 2024 NexusPubSub Contributors
 * @license MIT License
 */

#pragma once

#include <cstdint>
#include <memory>
#include <string>

namespace nexus {

// Forward declaration
class BusImpl;

/**
 * @class SubscriptionToken::Impl
 * @brief Internal implementation of SubscriptionToken.
 *
 * Holds the subscription ID and weak reference to the bus
 * for unsubscription on destruction.
 */
class SubscriptionToken::Impl {
public:
    Impl() = default;

    Impl(std::uint64_t id, std::string topic, std::weak_ptr<BusImpl> bus)
        : id_(id)
        , topic_(std::move(topic))
        , bus_(std::move(bus)) {}

    ~Impl() = default;

    [[nodiscard]] std::uint64_t id() const noexcept { return id_; }
    [[nodiscard]] const std::string& topic() const noexcept { return topic_; }
    [[nodiscard]] std::weak_ptr<BusImpl> bus() const noexcept { return bus_; }

    [[nodiscard]] bool valid() const noexcept { return id_ != 0 && !bus_.expired(); }

    void invalidate() noexcept {
        id_ = 0;
        bus_.reset();
    }

private:
    std::uint64_t id_{0};
    std::string topic_;
    std::weak_ptr<BusImpl> bus_;
};

}  // namespace nexus
