/**
 * @file nexus.hpp
 * @brief Convenience header that includes all NexusPubSub public headers.
 *
 * Include this single header to get access to the entire NexusPubSub API.
 *
 * @code
 * #include <nexus/nexus.hpp>
 *
 * int main() {
 *     auto& bus = nexus::Bus::get();
 *     auto token = bus.subscribe<int>("topic", [](auto msg) {
 *         std::cout << "Received: " << *msg << std::endl;
 *     });
 *     bus.publish<int>("topic", std::make_shared<const int>(42));
 * }
 * @endcode
 *
 * @copyright Copyright (c) 2024 NexusPubSub Contributors
 * @license MIT License
 */

#pragma once

// Core exports and macros
#include "nexus/export.hpp"

// Exception types
#include "nexus/exceptions.hpp"

// Configuration
#include "nexus/options.hpp"

// Subscription management
#include "nexus/token.hpp"

// Main API
#include "nexus/bus.hpp"

/**
 * @namespace nexus
 * @brief Root namespace for the NexusPubSub library.
 *
 * All public types, functions, and constants are defined within this namespace.
 *
 * ## Quick Start
 *
 * @code
 * #include <nexus/nexus.hpp>
 *
 * // Get the global bus
 * auto& bus = nexus::Bus::get();
 *
 * // Subscribe to a topic
 * auto token = bus.subscribe<std::string>("events",
 *     [](std::shared_ptr<const std::string> msg) {
 *         std::cout << "Event: " << *msg << std::endl;
 *     });
 *
 * // Publish a message
 * bus.publish<std::string>("events",
 *     std::make_shared<const std::string>("Hello!"));
 *
 * // Token automatically unsubscribes when destroyed
 * @endcode
 *
 * ## Key Types
 *
 * - @ref Bus - The central message bus
 * - @ref BusOptions - Configuration for Bus construction
 * - @ref SubscriptionToken - RAII handle for subscriptions
 * - @ref NexusException - Base class for all library exceptions
 * - @ref TypeMismatchError - Thrown on type safety violations
 */
