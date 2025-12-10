/**
 * @file topic_registry.hpp
 * @brief Sharded topic registry for scalable subscription management.
 *
 * The registry uses sharding to reduce lock contention when many threads
 * are publishing to different topics simultaneously.
 *
 * @copyright Copyright (c) 2024 NexusPubSub Contributors
 * @license MIT License
 */

#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <mutex>
#include <shared_mutex>
#include <string>
#include <typeindex>
#include <unordered_map>
#include <vector>

#include "envelope.hpp"
#include "subscriber_session.hpp"

namespace nexus {
namespace internal {

/**
 * @struct TopicData
 * @brief Internal data structure for a single topic.
 */
struct TopicData {
    /// The registered type for this topic
    std::type_index type{typeid(void)};

    /// Active subscribers to this topic
    std::vector<SubscriberSessionPtr> subscribers;

    /// Retained message (if any)
    Envelope retained;

    /// Whether a type has been registered
    bool hasType{false};
};

/**
 * @class TopicRegistry
 * @brief Sharded map for managing topics and subscriptions.
 *
 * The registry is divided into N shards (default 16), each with its own
 * mutex. Topics are assigned to shards based on their hash value.
 *
 * This design reduces contention when:
 * - Multiple threads publish to different topics
 * - Multiple threads subscribe/unsubscribe concurrently
 */
class TopicRegistry {
public:
    static constexpr std::size_t DEFAULT_SHARD_COUNT = 16;

    /**
     * @brief Constructs a registry with the specified number of shards.
     * @param shardCount Number of shards. Will be rounded up to nearest power of 2.
     */
    explicit TopicRegistry(std::size_t shardCount = DEFAULT_SHARD_COUNT);

    ~TopicRegistry() = default;

    // Non-copyable, non-movable
    TopicRegistry(const TopicRegistry&) = delete;
    TopicRegistry& operator=(const TopicRegistry&) = delete;
    TopicRegistry(TopicRegistry&&) = delete;
    TopicRegistry& operator=(TopicRegistry&&) = delete;

    /**
     * @brief Registers or validates a type for a topic.
     * @param topic The topic name.
     * @param type The type to register.
     * @return true if the type matches or was registered, false on mismatch.
     */
    bool registerType(const std::string& topic, std::type_index type);

    /**
     * @brief Gets the registered type for a topic.
     * @param topic The topic name.
     * @return The type_index, or typeid(void) if not registered.
     */
    std::type_index getType(const std::string& topic) const;

    /**
     * @brief Checks if a topic has a registered type.
     */
    bool hasType(const std::string& topic) const;

    /**
     * @brief Adds a subscriber to a topic.
     * @param topic The topic name.
     * @param session The subscriber session.
     * @return The retained envelope (if any) for immediate delivery.
     */
    Envelope addSubscriber(const std::string& topic, SubscriberSessionPtr session);

    /**
     * @brief Removes a subscriber from a topic.
     * @param topic The topic name.
     * @param subscriptionId The subscription ID to remove.
     * @return true if the subscriber was found and removed.
     */
    bool removeSubscriber(const std::string& topic, std::uint64_t subscriptionId);

    /**
     * @brief Gets all subscribers for a topic.
     * @param topic The topic name.
     * @return Vector of subscriber sessions (may be empty).
     */
    std::vector<SubscriberSessionPtr> getSubscribers(const std::string& topic) const;

    /**
     * @brief Gets the number of subscribers for a topic.
     */
    std::size_t subscriberCount(const std::string& topic) const;

    /**
     * @brief Stores a retained message for a topic.
     */
    void setRetained(const std::string& topic, const Envelope& envelope);

    /**
     * @brief Gets the retained message for a topic.
     */
    Envelope getRetained(const std::string& topic) const;

    /**
     * @brief Checks if a topic has a retained message.
     */
    bool hasRetained(const std::string& topic) const;

    /**
     * @brief Clears the retained message for a topic.
     */
    void clearRetained(const std::string& topic);

    /**
     * @brief Clears all retained messages.
     */
    void clearAllRetained();

    /**
     * @brief Gets the total number of subscribers across all topics.
     */
    std::size_t totalSubscriberCount() const;

    /**
     * @brief Gets the number of shards.
     */
    [[nodiscard]] std::size_t shardCount() const noexcept { return shards_.size(); }

private:
    struct Shard {
        mutable std::shared_mutex mutex;
        std::unordered_map<std::string, TopicData> topics;
    };

    std::size_t getShardIndex(const std::string& topic) const;
    Shard& getShard(const std::string& topic);
    const Shard& getShard(const std::string& topic) const;

    std::vector<Shard> shards_;
    std::size_t shardMask_;  // For fast modulo with power-of-2
};

}  // namespace internal
}  // namespace nexus
