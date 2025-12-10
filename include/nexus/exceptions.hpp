/**
 * @file exceptions.hpp
 * @brief Exception hierarchy for NexusPubSub library.
 *
 * Provides a structured exception system with a common base class
 * for all library exceptions, enabling fine-grained error handling.
 *
 * @copyright Copyright (c) 2024 NexusPubSub Contributors
 * @license MIT License
 */

#pragma once

#include <stdexcept>
#include <string>
#include <typeindex>

#include "nexus/export.hpp"

namespace nexus {

/**
 * @class NexusException
 * @brief Base class for all NexusPubSub exceptions.
 *
 * All exceptions thrown by the library derive from this class,
 * allowing users to catch all library exceptions with a single handler.
 *
 * @code
 * try {
 *     bus.subscribe<int>("topic", callback);
 * } catch (const nexus::NexusException& e) {
 *     std::cerr << "NexusPubSub error: " << e.what() << std::endl;
 * }
 * @endcode
 */
class NEXUS_API NexusException : public std::runtime_error {
public:
    /**
     * @brief Constructs exception with a message.
     * @param message Descriptive error message.
     */
    explicit NexusException(const std::string& message)
        : std::runtime_error(message) {}

    /**
     * @brief Constructs exception with a C-string message.
     * @param message Descriptive error message.
     */
    explicit NexusException(const char* message)
        : std::runtime_error(message) {}

    /**
     * @brief Virtual destructor for proper polymorphic destruction.
     */
    ~NexusException() noexcept override = default;
};

/**
 * @class TypeMismatchError
 * @brief Thrown when a subscriber's type doesn't match the topic's registered type.
 *
 * This exception is thrown during subscription when the requested type T
 * does not match the type previously established for the topic.
 *
 * @code
 * // If topic "sensor" was first published with int:
 * bus.publish<int>("sensor", std::make_shared<const int>(42));
 *
 * // This will throw TypeMismatchError:
 * bus.subscribe<std::string>("sensor", [](auto msg) {});
 * @endcode
 */
class NEXUS_API TypeMismatchError : public NexusException {
public:
    /**
     * @brief Constructs a TypeMismatchError with full context.
     * @param topic The topic name where the mismatch occurred.
     * @param expected The type_index of the expected (registered) type.
     * @param actual The type_index of the type that was requested.
     */
    TypeMismatchError(const std::string& topic,
                      std::type_index expected,
                      std::type_index actual)
        : NexusException(buildMessage(topic, expected, actual))
        , topic_(topic)
        , expected_type_(expected)
        , actual_type_(actual) {}

    /**
     * @brief Gets the topic name where the mismatch occurred.
     * @return The topic name.
     */
    [[nodiscard]] const std::string& topic() const noexcept { return topic_; }

    /**
     * @brief Gets the expected (registered) type.
     * @return Type index of the expected type.
     */
    [[nodiscard]] std::type_index expected_type() const noexcept { return expected_type_; }

    /**
     * @brief Gets the actual (requested) type.
     * @return Type index of the actual type.
     */
    [[nodiscard]] std::type_index actual_type() const noexcept { return actual_type_; }

private:
    std::string topic_;
    std::type_index expected_type_;
    std::type_index actual_type_;

    static std::string buildMessage(const std::string& topic,
                                    std::type_index expected,
                                    std::type_index actual) {
        return "Type mismatch on topic '" + topic + "': expected '" +
               std::string(expected.name()) + "', got '" +
               std::string(actual.name()) + "'";
    }
};

/**
 * @class InvalidOperationError
 * @brief Thrown when an operation is invalid in the current state.
 *
 * Examples include publishing to a shutdown bus or subscribing
 * after the bus has been destroyed.
 */
class NEXUS_API InvalidOperationError : public NexusException {
public:
    /**
     * @brief Constructs exception with a message.
     * @param message Descriptive error message.
     */
    explicit InvalidOperationError(const std::string& message)
        : NexusException(message) {}

    /**
     * @brief Constructs exception with a C-string message.
     * @param message Descriptive error message.
     */
    explicit InvalidOperationError(const char* message)
        : NexusException(message) {}
};

/**
 * @class SubscriptionError
 * @brief Thrown when a subscription operation fails.
 *
 * This can occur when the topic registry is corrupted or
 * when internal resources cannot be allocated.
 */
class NEXUS_API SubscriptionError : public NexusException {
public:
    /**
     * @brief Constructs exception with a message.
     * @param message Descriptive error message.
     */
    explicit SubscriptionError(const std::string& message)
        : NexusException(message) {}

    /**
     * @brief Constructs exception with a C-string message.
     * @param message Descriptive error message.
     */
    explicit SubscriptionError(const char* message)
        : NexusException(message) {}
};

}  // namespace nexus
