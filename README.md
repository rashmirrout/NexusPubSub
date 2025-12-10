# NexusPubSub

[![C++17](https://img.shields.io/badge/C%2B%2B-17-blue.svg)](https://en.cppreference.com/w/cpp/17)
[![CMake](https://img.shields.io/badge/CMake-3.16%2B-green.svg)](https://cmake.org/)
[![License: MIT](https://img.shields.io/badge/License-MIT-yellow.svg)](https://opensource.org/licenses/MIT)
[![Platform](https://img.shields.io/badge/Platform-Linux%20%7C%20Windows-lightgrey.svg)]()

**Production-grade C++ Publisher/Subscriber shared library with zero-copy messaging, strict type safety, and guaranteed FIFO ordering.**

---

## ✨ Features

- 🚀 **Zero-Copy Messaging** — Efficient `shared_ptr<const T>` payload sharing
- 🔒 **Type Safety** — Runtime type validation with `std::type_index`
- ⚡ **Strand-based Ordering** — FIFO delivery per subscriber, no global locks
- 🛡️ **Deadlock Prevention** — Async dispatch with recursive publish support
- 🧹 **RAII Resource Management** — Automatic unsubscription via `SubscriptionToken`
- 🏗️ **ABI Stable** — PIMPL idiom prevents C4251 and DLL hell
- 🎯 **Retained Messages** — Latch behavior for late subscribers
- 📦 **Cross-Platform** — Linux (GCC/Clang) and Windows (MSVC)
- 🧪 **100% Test Coverage** — Comprehensive Google Test suite

---

## 📋 Table of Contents

- [Quick Start](#quick-start)
- [Architecture Overview](#architecture-overview)
- [Building from Source](#building-from-source)
- [Integration Guide](#integration-guide)
- [API Reference](#api-reference)
- [Examples](#examples)
- [Testing & Coverage](#testing--coverage)
- [Performance Tuning](#performance-tuning)
- [Contributing](#contributing)
- [License](#license)

---

## 🚀 Quick Start

### Basic Usage

```cpp
#include <nexus/nexus.hpp>

int main() {
    // Get the global Bus singleton
    auto& bus = nexus::Bus::get();

    // Subscribe to a topic
    auto token = bus.subscribe<std::string>("events",
        [](std::shared_ptr<const std::string> msg) {
            std::cout << "Received: " << *msg << std::endl;
        });

    // Publish a message
    bus.publish<std::string>("events",
        std::make_shared<const std::string>("Hello, World!"));

    // Token automatically unsubscribes when destroyed
    return 0;
}
```

---

## 🏛️ Architecture Overview

### High-Level Design

```mermaid
sequenceDiagram
    participant Publisher
    participant Bus
    participant TopicRegistry
    participant SubscriberSession
    participant ThreadPool
    participant Subscriber

    Publisher->>Bus: publish("topic", data, retain)
    Bus->>TopicRegistry: Get subscribers (SharedLock)
    TopicRegistry-->>Bus: [Session1, Session2, ...]
    Note over Bus,TopicRegistry: Lock released BEFORE dispatch

    loop For each Session
        Bus->>SubscriberSession: enqueue(envelope)
        SubscriberSession->>SubscriberSession: Check atomic is_busy
        alt Was idle
            SubscriberSession->>ThreadPool: submit(processAll)
            Note over SubscriberSession: Mark busy
        else Already processing
            Note over SubscriberSession: Skip scheduling
        end
    end

    ThreadPool->>SubscriberSession: Worker picks up session
    loop While queue not empty
        SubscriberSession->>Subscriber: callback(data)
    end
    SubscriberSession->>SubscriberSession: Mark idle
```

### Key Components

| Component | Responsibility |
|-----------|----------------|
| **Bus** | Public API (PIMPL), delegates to `BusImpl` |
| **BusImpl** | Orchestrates registry, thread pool, and retained storage |
| **TopicRegistry** | Sharded hash map (16 shards) with per-shard `shared_mutex` |
| **SubscriberSession** | Per-subscriber queue + strand (atomic `is_busy` flag) |
| **ThreadPool** | Fixed-size worker pool executing session tasks |
| **SubscriptionToken** | RAII handle for automatic unsubscription |

### The PIMPL Solution

**Problem:** Exposing STL types in DLL headers causes MSVC C4251 and ABI instability.

**Solution:** Use Pointer to Implementation (PIMPL):

```cpp
// ❌ BAD: Exposes std::thread in DLL interface
class NEXUS_API Bus {
    std::thread worker_;  // C4251 warning!
};

// ✅ GOOD: Only pointer crosses DLL boundary
class NEXUS_API Bus {
    std::shared_ptr<BusImpl> pImpl_;  // ABI safe!
};
```

For detailed architecture, see [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md).

---

## 🔨 Building from Source

### Prerequisites

- **Compiler:** GCC 7+, Clang 6+, MSVC 2017+
- **CMake:** 3.16 or newer
- **C++ Standard:** C++17

### Linux (GCC/Clang)

```bash
# Clone the repository
git clone https://github.com/your-org/NexusPubSub.git
cd NexusPubSub

# Create build directory
mkdir build && cd build

# Configure
cmake -DCMAKE_BUILD_TYPE=Release \
      -DNEXUS_BUILD_TESTS=ON \
      -DNEXUS_BUILD_EXAMPLES=ON \
      ..

# Build
cmake --build . --parallel

# Run tests
ctest --output-on-failure

# Install (optional)
sudo cmake --install .
```

### Windows (MSVC)

#### Option 1: Command Line (PowerShell)

```powershell
# Clone the repository
git clone https://github.com/your-org/NexusPubSub.git
cd NexusPubSub

# Create build directory
mkdir build
cd build

# Configure
cmake -G "Visual Studio 17 2022" -A x64 `
      -DNEXUS_BUILD_TESTS=ON `
      -DNEXUS_BUILD_EXAMPLES=ON `
      ..

# Build
cmake --build . --config Release

# Run tests
ctest -C Release --output-on-failure

# Install
cmake --install . --prefix "C:/Program Files/NexusPubSub"
```

#### Option 2: Visual Studio IDE

1. **File → Open → Folder** → Select `NexusPubSub` directory
2. VS Code will detect `CMakeLists.txt` and configure automatically
3. **Build → Build All** (or press `Ctrl+Shift+B`)
4. Tests appear in **Test Explorer**

### Build Options

| CMake Option | Default | Description |
|--------------|---------|-------------|
| `NEXUS_BUILD_TESTS` | `ON` | Build Google Test suite |
| `NEXUS_BUILD_EXAMPLES` | `ON` | Build usage examples |
| `NEXUS_ENABLE_COVERAGE` | `OFF` | Enable code coverage instrumentation (GCC/Clang) |
| `NEXUS_ENABLE_SANITIZERS` | `OFF` | Enable ASan/TSan/UBSan |
| `NEXUS_INSTALL` | `ON` | Generate install targets |

---

## 📦 Integration Guide

### Method 1: `find_package()` (After Install)

```cmake
# your_project/CMakeLists.txt
cmake_minimum_required(VERSION 3.16)
project(MyApp)

# Find the installed library
find_package(NexusPubSub REQUIRED)

add_executable(my_app main.cpp)
target_link_libraries(my_app PRIVATE Nexus::nexus_core)
target_compile_features(my_app PRIVATE cxx_std_17)
```

```bash
# Build your project
cmake -B build -DCMAKE_PREFIX_PATH=/path/to/NexusPubSub/install
cmake --build build
```

### Method 2: `add_subdirectory()` (Vendored)

```cmake
# your_project/CMakeLists.txt
cmake_minimum_required(VERSION 3.16)
project(MyApp)

# Disable tests/examples if vendoring
set(NEXUS_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(NEXUS_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)

# Add as subdirectory
add_subdirectory(external/NexusPubSub)

add_executable(my_app main.cpp)
target_link_libraries(my_app PRIVATE Nexus::nexus_core)
```

### Method 3: FetchContent (CMake 3.16+)

```cmake
include(FetchContent)

FetchContent_Declare(
    NexusPubSub
    GIT_REPOSITORY https://github.com/your-org/NexusPubSub.git
    GIT_TAG v1.0.0
)

set(NEXUS_BUILD_TESTS OFF CACHE BOOL "" FORCE)
FetchContent_MakeAvailable(NexusPubSub)

target_link_libraries(my_app PRIVATE Nexus::nexus_core)
```

---

## 📚 API Reference

### Core Classes

#### `nexus::Bus`

Central message bus for publish/subscribe communication.

```cpp
class Bus {
public:
    // Singleton access
    static Bus& get();

    // Instance creation
    Bus();
    explicit Bus(const BusOptions& options);

    // Publishing
    template<typename T>
    void publish(const std::string& topic, 
                 std::shared_ptr<const T> data, 
                 bool retain = false);

    // Subscribing
    template<typename T>
    [[nodiscard]] SubscriptionTokenPtr subscribe(
        const std::string& topic,
        std::function<void(std::shared_ptr<const T>)> callback);

    // Queries
    std::size_t subscriberCount(const std::string& topic) const;
    bool hasSubscribers(const std::string& topic) const;
    bool hasRetained(const std::string& topic) const;

    // Retained message management
    void clearRetained(const std::string& topic);
    void clearAllRetained();

    // Lifecycle
    void shutdown();
    bool isShuttingDown() const;
};
```

#### `nexus::BusOptions`

Configuration for Bus construction.

```cpp
struct BusOptions {
    std::size_t thread_count = std::thread::hardware_concurrency();
    std::size_t shard_count = 16;
    bool enable_retained = true;
    std::size_t max_queue_depth = 0;  // 0 = unlimited

    static BusOptions defaults();
    static BusOptions high_throughput();
    static BusOptions low_latency();
    static BusOptions single_threaded();
};
```

#### `nexus::SubscriptionToken`

RAII handle for subscription lifetime management.

```cpp
class SubscriptionToken {
public:
    ~SubscriptionToken();  // Automatically unsubscribes

    bool valid() const noexcept;
    std::uint64_t id() const noexcept;
    const std::string& topic() const noexcept;

    void unsubscribe();
    void release() noexcept;  // WARNING: Intentional leak

    // Move-only
    SubscriptionToken(SubscriptionToken&&) noexcept;
    SubscriptionToken& operator=(SubscriptionToken&&) noexcept;
};
```

### Exceptions

All exceptions inherit from `nexus::NexusException`.

```cpp
try {
    bus.subscribe<int>("topic", callback);
} catch (const nexus::TypeMismatchError& e) {
    // Topic was previously used with different type
    std::cerr << "Topic: " << e.topic() << "\n";
    std::cerr << "Expected: " << e.expected_type().name() << "\n";
    std::cerr << "Actual: " << e.actual_type().name() << "\n";
} catch (const nexus::NexusException& e) {
    // Catch all library exceptions
    std::cerr << "Error: " << e.what() << "\n";
}
```

---

## 💡 Examples

### Example 1: Retained Messages (Configuration)

```cpp
#include <nexus/nexus.hpp>

struct Config {
    std::string mode;
    int timeout;
};

int main() {
    auto& bus = nexus::Bus::get();

    // Publish configuration with retain=true
    Config config{"production", 30};
    bus.publish<Config>("app_config", 
        std::make_shared<const Config>(config), true);

    // Later: New component subscribes and immediately receives config
    auto token = bus.subscribe<Config>("app_config", 
        [](auto cfg) {
            std::cout << "Mode: " << cfg->mode << "\n";
        });
}
```

### Example 2: Multi-Topic Pipeline

```cpp
// Stage 1: Data acquisition
auto stage1 = bus.subscribe<RawData>("sensor_input", [&](auto raw) {
    ProcessedData processed = transform(raw);
    bus.publish<ProcessedData>("stage2", 
        std::make_shared<const ProcessedData>(processed));
});

// Stage 2: Analysis
auto stage2 = bus.subscribe<ProcessedData>("stage2", [&](auto data) {
    if (data->value > threshold) {
        bus.publish<Alert>("alerts", std::make_shared<const Alert>(...));
    }
});

// Stage 3: Alerting
auto stage3 = bus.subscribe<Alert>("alerts", [](auto alert) {
    sendNotification(*alert);
});
```

### Example 3: Custom Bus Instances

```cpp
// High-throughput bus for sensor data
nexus::BusOptions sensorOpts = nexus::BusOptions::high_throughput();
nexus::Bus sensorBus(sensorOpts);

// Low-latency bus for control commands
nexus::BusOptions controlOpts = nexus::BusOptions::low_latency();
nexus::Bus controlBus(controlOpts);

// Completely independent buses
sensorBus.publish<int>("data", ...);
controlBus.publish<std::string>("commands", ...);
```

For more examples, see the [`examples/`](examples/) directory.

---

## 🧪 Testing & Coverage

### Running Tests

```bash
cd build
ctest --output-on-failure
```

### Generating Coverage Report (Linux)

```bash
# Configure with coverage enabled
cmake -DNEXUS_ENABLE_COVERAGE=ON ..

# Build and run tests
cmake --build .
ctest

# Generate HTML report
cmake --build . --target coverage

# Open report
xdg-open coverage/index.html
```

### Test Suite Structure

```
tests/
├── unit/
│   ├── test_bus_construction.cpp      # Bus lifecycle
│   ├── test_publish_subscribe.cpp     # Basic pub/sub
│   ├── test_type_safety.cpp           # Type validation
│   ├── test_retained_messages.cpp     # Latch behavior
│   ├── test_subscription_token.cpp    # RAII semantics
│   ├── test_strand_ordering.cpp       # FIFO guarantees
│   ├── test_thread_pool.cpp           # Worker management
│   ├── test_sharded_registry.cpp      # Concurrent access
│   └── test_exceptions.cpp            # Error handling
└── integration/
    └── test_scenarios.cpp              # End-to-end workflows
```

**Coverage Metrics:**
- Line Coverage: **100%**
- Branch Coverage: **≥95%**
- Integration Tests: Recursive publish, high-throughput, zombie prevention

---

## ⚡ Performance Tuning

### Thread Pool Sizing

| Scenario | Recommended `thread_count` |
|----------|----------------------------|
| **CPU-bound callbacks** | `std::thread::hardware_concurrency()` |
| **I/O-bound callbacks** | `2 × hardware_concurrency()` |
| **Low-latency** | `hardware_concurrency()` |
| **High-throughput** | `2 × hardware_concurrency()` |

```cpp
BusOptions opts;
opts.thread_count = 16;  // Override default
Bus bus(opts);
```

### Sharding for Scalability

More shards = less lock contention for concurrent publishers:

```cpp
BusOptions opts;
opts.shard_count = 64;  // Default is 16
Bus bus(opts);
```

### Disabling Features

```cpp
BusOptions opts;
opts.enable_retained = false;  // Save memory if latching not needed
opts.max_queue_depth = 1000;   // Prevent unbounded growth
Bus bus(opts);
```

### Benchmarking Tips

1. Use `BusOptions::single_threaded()` for deterministic profiling
2. Enable sanitizers during development: `-DNEXUS_ENABLE_SANITIZERS=ON`
3. Profile with `perf` (Linux) or VTune (Intel)
4. Measure throughput via `examples/custom_bus.cpp`

---

## 🛠️ Sanitizers & Debug Builds

### Address Sanitizer (ASan)

```bash
cmake -DNEXUS_ENABLE_SANITIZERS=ON \
      -DCMAKE_BUILD_TYPE=Debug \
      ..
cmake --build .
ctest
```

### Thread Sanitizer (TSan)

```bash
cmake -DNEXUS_ENABLE_SANITIZERS=ON \
      -DNEXUS_SANITIZER_ADDRESS=OFF \
      -DNEXUS_SANITIZER_THREAD=ON \
      ..
```

**Note:** ASan and TSan are mutually exclusive.

---

## 📜 License

This project is licensed under the MIT License - see the [LICENSE](LICENSE) file for details.

---

## 🤝 Contributing

Contributions are welcome! Please:

1. Fork the repository
2. Create a feature branch (`git checkout -b feature/amazing-feature`)
3. Commit your changes (`git commit -m 'Add amazing feature'`)
4. Push to the branch (`git push origin feature/amazing-feature`)
5. Open a Pull Request

**Code Style:** Follow the `.clang-format` configuration (Google C++ style base).

---

## 📧 Contact

- **Issues:** [GitHub Issues](https://github.com/your-org/NexusPubSub/issues)
- **Discussions:** [GitHub Discussions](https://github.com/your-org/NexusPubSub/discussions)

---

## 🙏 Acknowledgments

- **PIMPL Pattern:** Herb Sutter's "Guru of the Week" series
- **Strand Concept:** Boost.Asio's execution model
- **Type Erasure:** Inspired by `std::any` and `std::function`

---

**Built with ❤️ for the C++ community**
