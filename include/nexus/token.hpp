/**
 * @file token.hpp
 * @brief RAII subscription token for automatic unsubscription.
 *
 * The SubscriptionToken provides automatic resource management for
 * subscriptions. When the token is destroyed, the subscription is
 * automatically canceled.
 *
 * @copyright Copyright (c) 2024 NexusPubSub Contributors
 * @license MIT License
 */

#pragma once

#include <memory>
#include <string>

#include "nexus/export.hpp"

namespace nexus {

// Forward declarations
class BusImpl;

/**
 * @class SubscriptionToken
 * @brief RAII handle for managing subscription lifetime.
 *
 * This class represents an active subscription to a topic. When the token
 * is destroyed (goes out of scope), the subscription is automatically
 * canceled across the DLL boundary.
 *
 * The token is move-only and marked [[nodiscard]] to prevent accidental
 * immediate destruction.
 *
 * @code
 * class MyComponent {
 *     std::shared_ptr<nexus::SubscriptionToken> token_;
 *
 * public:
 *     void init(nexus::Bus& bus) {
 *         token_ = bus.subscribe<int>("topic", [this](auto data) {
 *             handleData(*data);
 *         });
 *     }
 *     // When MyComponent is destroyed, token_ is destroyed,
 *     // and the subscription is automatically canceled.
 * };
 * @endcode
 */
class NEXUS_API SubscriptionToken {
public:
    /**
     * @brief Default constructor creates an empty (invalid) token.
     */
    SubscriptionToken() noexcept;

    /**
     * @brief Destructor - unsubscribes if the token is valid.
     *
     * This is the key RAII mechanism: destruction triggers unsubscription.
     */
    ~SubscriptionToken();

    // Move-only semantics
    SubscriptionToken(SubscriptionToken&& other) noexcept;
    SubscriptionToken& operator=(SubscriptionToken&& other) noexcept;

    // Non-copyable
    SubscriptionToken(const SubscriptionToken&) = delete;
    SubscriptionToken& operator=(const SubscriptionToken&) = delete;

    /**
     * @brief Checks if the token represents a valid subscription.
     * @return true if the token is valid, false if empty or moved-from.
     */
    [[nodiscard]] bool valid() const noexcept;

    /**
     * @brief Explicit boolean conversion.
     * @return true if valid, false otherwise.
     */
    explicit operator bool() const noexcept { return valid(); }

    /**
     * @brief Gets the subscription ID.
     * @return Unique identifier for this subscription, or 0 if invalid.
     */
    [[nodiscard]] std::uint64_t id() const noexcept;

    /**
     * @brief Gets the topic this subscription is for.
     * @return Topic name, or empty string if invalid.
     */
    [[nodiscard]] const std::string& topic() const noexcept;

    /**
     * @brief Manually unsubscribe before token destruction.
     *
     * After calling this, the token becomes invalid and the destructor
     * will be a no-op. This is useful when you want to unsubscribe
     * at a specific point rather than relying on scope.
     */
    void unsubscribe();

    /**
     * @brief Releases ownership without unsubscribing.
     *
     * After calling this, the token becomes invalid but the subscription
     * remains active. Use with caution - the subscription will never
     * be automatically cleaned up.
     *
     * @warning This can lead to "zombie subscribers" if misused.
     */
    void release() noexcept;

private:
    // Private constructor used by Bus::subscribe()
    friend class Bus;
    friend class BusImpl;

    SubscriptionToken(std::uint64_t id,
                      const std::string& topic,
                      std::weak_ptr<BusImpl> bus);

    // PIMPL to hide implementation details
    class Impl;
    std::unique_ptr<Impl> pImpl_;
};

/**
 * @typedef SubscriptionTokenPtr
 * @brief Shared pointer to a SubscriptionToken for convenient storage.
 */
using SubscriptionTokenPtr = std::shared_ptr<SubscriptionToken>;

}  // namespace nexus
