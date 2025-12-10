/**
 * @file envelope.hpp
 * @brief Internal message envelope for type-erased data transport.
 *
 * The Envelope wraps messages with metadata for routing and type safety.
 * This is an internal header not exposed to library users.
 *
 * @copyright Copyright (c) 2024 NexusPubSub Contributors
 * @license MIT License
 */

#pragma once

#include <chrono>
#include <memory>
#include <typeindex>

namespace nexus {
namespace internal {

/**
 * @struct Envelope
 * @brief Type-erased message container with metadata.
 *
 * The Envelope is the internal representation of a message as it moves
 * through the system. It contains:
 * - The payload (type-erased as void*)
 * - The original type information (for safety checks)
 * - Timestamp of creation
 * - Retention flag
 */
struct Envelope {
    /// The actual message data, type-erased
    std::shared_ptr<const void> payload;

    /// Original type for runtime type checking
    std::type_index type;

    /// When the message was created
    std::chrono::steady_clock::time_point timestamp;

    /// Whether this message should be retained for late subscribers
    bool retained;

    /**
     * @brief Constructs an Envelope with all fields.
     */
    Envelope(std::shared_ptr<const void> data,
             std::type_index t,
             bool retain = false)
        : payload(std::move(data))
        , type(t)
        , timestamp(std::chrono::steady_clock::now())
        , retained(retain) {}

    /**
     * @brief Default constructor for empty envelope.
     */
    Envelope()
        : payload(nullptr)
        , type(typeid(void))
        , timestamp()
        , retained(false) {}

    /**
     * @brief Checks if the envelope contains data.
     */
    [[nodiscard]] bool empty() const noexcept { return payload == nullptr; }

    /**
     * @brief Gets the age of this message.
     */
    [[nodiscard]] std::chrono::nanoseconds age() const noexcept {
        return std::chrono::steady_clock::now() - timestamp;
    }
};

}  // namespace internal
}  // namespace nexus
