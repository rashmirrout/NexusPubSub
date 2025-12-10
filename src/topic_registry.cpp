/**
 * @file topic_registry.cpp
 * @brief Implementation of TopicRegistry.
 *
 * @copyright Copyright (c) 2024 NexusPubSub Contributors
 * @license MIT License
 */

#include "topic_registry.hpp"

#include <algorithm>
#include <cmath>
#include <functional>

namespace nexus {
namespace internal {

namespace {

// Round up to the next power of 2
std::size_t nextPowerOf2(std::size_t n) {
    if (n == 0) return 1;
    n--;
    n |= n >> 1;
    n |= n >> 2;
    n |= n >> 4;
    n |= n >> 8;
    n |= n >> 16;
    n |= n >> 32;
    return n + 1;
}

}  // namespace

TopicRegistry::TopicRegistry(std::size_t shardCount) {
    // Round up to power of 2 for fast modulo
    shardCount = std::max<std::size_t>(shardCount, 1);
    shardCount = nextPowerOf2(shardCount);

    shards_.resize(shardCount);
    shardMask_ = shardCount - 1;
}

std::size_t TopicRegistry::getShardIndex(const std::string& topic) const {
    std::size_t hash = std::hash<std::string>{}(topic);
    return hash & shardMask_;
}

TopicRegistry::Shard& TopicRegistry::getShard(const std::string& topic) {
    return shards_[getShardIndex(topic)];
}

const TopicRegistry::Shard& TopicRegistry::getShard(const std::string& topic) const {
    return shards_[getShardIndex(topic)];
}

bool TopicRegistry::registerType(const std::string& topic, std::type_index type) {
    Shard& shard = getShard(topic);
    std::unique_lock<std::shared_mutex> lock(shard.mutex);

    auto& data = shard.topics[topic];
    if (!data.hasType) {
        data.type = type;
        data.hasType = true;
        return true;
    }

    return data.type == type;
}

std::type_index TopicRegistry::getType(const std::string& topic) const {
    const Shard& shard = getShard(topic);
    std::shared_lock<std::shared_mutex> lock(shard.mutex);

    auto it = shard.topics.find(topic);
    if (it != shard.topics.end() && it->second.hasType) {
        return it->second.type;
    }
    return std::type_index(typeid(void));
}

bool TopicRegistry::hasType(const std::string& topic) const {
    const Shard& shard = getShard(topic);
    std::shared_lock<std::shared_mutex> lock(shard.mutex);

    auto it = shard.topics.find(topic);
    return it != shard.topics.end() && it->second.hasType;
}

Envelope TopicRegistry::addSubscriber(const std::string& topic, SubscriberSessionPtr session) {
    Shard& shard = getShard(topic);
    std::unique_lock<std::shared_mutex> lock(shard.mutex);

    auto& data = shard.topics[topic];
    data.subscribers.push_back(std::move(session));

    // Return retained message for immediate delivery
    return data.retained;
}

bool TopicRegistry::removeSubscriber(const std::string& topic, std::uint64_t subscriptionId) {
    Shard& shard = getShard(topic);
    std::unique_lock<std::shared_mutex> lock(shard.mutex);

    auto topicIt = shard.topics.find(topic);
    if (topicIt == shard.topics.end()) {
        return false;
    }

    auto& subscribers = topicIt->second.subscribers;
    auto it = std::remove_if(subscribers.begin(), subscribers.end(),
                             [subscriptionId](const SubscriberSessionPtr& s) {
                                 return s && s->id() == subscriptionId;
                             });

    if (it != subscribers.end()) {
        subscribers.erase(it, subscribers.end());
        return true;
    }
    return false;
}

std::vector<SubscriberSessionPtr> TopicRegistry::getSubscribers(const std::string& topic) const {
    const Shard& shard = getShard(topic);
    std::shared_lock<std::shared_mutex> lock(shard.mutex);

    auto it = shard.topics.find(topic);
    if (it != shard.topics.end()) {
        return it->second.subscribers;
    }
    return {};
}

std::size_t TopicRegistry::subscriberCount(const std::string& topic) const {
    const Shard& shard = getShard(topic);
    std::shared_lock<std::shared_mutex> lock(shard.mutex);

    auto it = shard.topics.find(topic);
    if (it != shard.topics.end()) {
        return it->second.subscribers.size();
    }
    return 0;
}

void TopicRegistry::setRetained(const std::string& topic, const Envelope& envelope) {
    Shard& shard = getShard(topic);
    std::unique_lock<std::shared_mutex> lock(shard.mutex);

    shard.topics[topic].retained = envelope;
}

Envelope TopicRegistry::getRetained(const std::string& topic) const {
    const Shard& shard = getShard(topic);
    std::shared_lock<std::shared_mutex> lock(shard.mutex);

    auto it = shard.topics.find(topic);
    if (it != shard.topics.end()) {
        return it->second.retained;
    }
    return {};
}

bool TopicRegistry::hasRetained(const std::string& topic) const {
    const Shard& shard = getShard(topic);
    std::shared_lock<std::shared_mutex> lock(shard.mutex);

    auto it = shard.topics.find(topic);
    return it != shard.topics.end() && !it->second.retained.empty();
}

void TopicRegistry::clearRetained(const std::string& topic) {
    Shard& shard = getShard(topic);
    std::unique_lock<std::shared_mutex> lock(shard.mutex);

    auto it = shard.topics.find(topic);
    if (it != shard.topics.end()) {
        it->second.retained = Envelope{};
    }
}

void TopicRegistry::clearAllRetained() {
    for (auto& shard : shards_) {
        std::unique_lock<std::shared_mutex> lock(shard.mutex);
        for (auto& [topic, data] : shard.topics) {
            data.retained = Envelope{};
        }
    }
}

std::size_t TopicRegistry::totalSubscriberCount() const {
    std::size_t total = 0;
    for (const auto& shard : shards_) {
        std::shared_lock<std::shared_mutex> lock(shard.mutex);
        for (const auto& [topic, data] : shard.topics) {
            total += data.subscribers.size();
        }
    }
    return total;
}

}  // namespace internal
}  // namespace nexus
