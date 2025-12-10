/**
 * @file options.hpp
 * @brief Configuration options for the NexusPubSub Bus.
 *
 * Provides a structured way to configure the message bus at construction time.
 * All options have sensible defaults for common use cases.
 *
 * @copyright Copyright (c) 2024 NexusPubSub Contributors
 * @license MIT License
 */

#pragma once

#include <cstddef>
#include <thread>

#include "nexus/export.hpp"

namespace nexus {

/**
 * @struct BusOptions
 * @brief Configuration options for Bus construction.
 *
 * Use this struct to customize the behavior of a Bus instance.
 * All fields have sensible defaults.
 *
 * @code
 * nexus::BusOptions options;
 * options.thread_count = 4;
 * options.shard_count = 8;
 * options.enable_retained = true;
 *
 * nexus::Bus bus(options);
 * @endcode
 */
struct NEXUS_API BusOptions {
    /**
     * @brief Number of worker threads in the thread pool.
     *
     * Default: `std::thread::hardware_concurrency()` (number of CPU cores).
     * Minimum: 1. Values less than 1 will be clamped to 1.
     *
     * For I/O-bound workloads, consider using 2x the number of cores.
     * For CPU-bound callbacks, use the number of cores or fewer.
     */
    std::size_t thread_count = std::thread::hardware_concurrency();

    /**
     * @brief Number of shards in the topic registry.
     *
     * Default: 16. Must be a power of 2 for optimal hash distribution.
     *
     * Higher shard counts reduce lock contention when many threads
     * are publishing to different topics simultaneously.
     * Lower shard counts reduce memory overhead.
     *
     * Recommended values: 8, 16, 32, 64.
     */
    std::size_t shard_count = 16;

    /**
     * @brief Enable retained message support.
     *
     * Default: true.
     *
     * When enabled, messages published with `retain=true` are stored
     * and immediately delivered to new subscribers on that topic.
     *
     * Disable this if you don't need "latch" behavior and want to
     * reduce memory usage.
     */
    bool enable_retained = true;

    /**
     * @brief Maximum queue depth per subscriber before back-pressure.
     *
     * Default: 0 (unlimited).
     *
     * When set to a positive value, if a subscriber's queue exceeds
     * this depth, publish() will block until the queue drains.
     *
     * This prevents unbounded memory growth when a slow subscriber
     * cannot keep up with publishers.
     */
    std::size_t max_queue_depth = 0;

    /**
     * @brief Creates default options.
     * @return BusOptions with default values.
     */
    static BusOptions defaults() { return BusOptions{}; }

    /**
     * @brief Creates options optimized for high throughput.
     * @return BusOptions configured for maximum throughput.
     */
    static BusOptions high_throughput() {
        BusOptions opts;
        opts.thread_count = std::thread::hardware_concurrency() * 2;
        opts.shard_count = 64;
        opts.enable_retained = false;
        opts.max_queue_depth = 0;
        return opts;
    }

    /**
     * @brief Creates options optimized for low latency.
     * @return BusOptions configured for minimum latency.
     */
    static BusOptions low_latency() {
        BusOptions opts;
        opts.thread_count = std::thread::hardware_concurrency();
        opts.shard_count = 32;
        opts.enable_retained = true;
        opts.max_queue_depth = 100;
        return opts;
    }

    /**
     * @brief Creates single-threaded options for testing.
     * @return BusOptions with single worker thread.
     */
    static BusOptions single_threaded() {
        BusOptions opts;
        opts.thread_count = 1;
        opts.shard_count = 1;
        opts.enable_retained = true;
        opts.max_queue_depth = 0;
        return opts;
    }
};

}  // namespace nexus
