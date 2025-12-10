# NexusPubSub - AI Development Context

> **Generated:** December 8, 2025  
> **Purpose:** Complete implementation context for the NexusPubSub C++ Publisher/Subscriber library

---

## 1. Project Overview

**Primary Objectives:**
- Design, document, and implement a production-grade C++ Publisher/Subscriber library named `NexusPubSub`
- Shared library (.dll/.so), not header-only
- Cross-platform: Linux (GCC/Clang) and Windows (MSVC) using CMake
- Explicit requirements: PIMPL idiom, Strand pattern, type safety, RAII, zero-copy memory model, sharded topic registry
- Comprehensive tests with 100% coverage using Google Test
- Full documentation with Mermaid diagrams

**Approved Enhancements:**
- Runtime-configurable thread pool via `BusOptions`
- Custom exception hierarchy (`NexusException` base)
- Singleton + instance-based patterns
- Coverage targets (lcov/gcov for Linux, OpenCppCoverage for Windows)
- Sanitizer support (ASan, TSan, UBSan)

---

## 2. Technical Foundation

| Aspect | Implementation |
|--------|----------------|
| **Language Standard** | C++17 |
| **Build System** | CMake 3.16+ |
| **Library Type** | Shared (.dll on Windows, .so on Linux) |
| **ABI Stability** | PIMPL idiom (solves MSVC C4251) |
| **Concurrency** | Strand pattern with atomic `is_busy` flag |
| **Type Safety** | `std::type_index` runtime checks |
| **Memory Model** | Zero-copy via `shared_ptr<const T>` |
| **Testing** | Google Test via CMake FetchContent |
| **Coverage** | lcov/gcov (Linux), OpenCppCoverage (Windows) |
| **Sanitizers** | ASan, TSan (mutually exclusive), UBSan, LSan |

---

## 3. Complete File Structure

```
NexusPubSub/
├── README.md                          # User manual with Mermaid diagrams
├── .gitignore                         # Build/IDE/coverage exclusions
├── .clang-format                      # Google C++ style (4-space indent)
├── CMakeLists.txt                     # Root build configuration
│
├── cmake/
│   ├── Sanitizers.cmake               # ASan/TSan/UBSan flags
│   └── NexusPubSubConfig.cmake.in     # Package config template
│
├── include/nexus/                     # PUBLIC API HEADERS
│   ├── export.hpp                     # NEXUS_API macro (dllexport/visibility)
│   ├── exceptions.hpp                 # NexusException hierarchy
│   ├── options.hpp                    # BusOptions configuration struct
│   ├── token.hpp                      # SubscriptionToken (RAII, move-only)
│   ├── bus.hpp                        # Bus class (PIMPL, singleton + instance)
│   └── nexus.hpp                      # Umbrella header
│
├── src/                               # PRIVATE IMPLEMENTATION
│   ├── CMakeLists.txt                 # nexus_core SHARED target
│   ├── envelope.hpp                   # Internal message wrapper
│   ├── subscriber_session.hpp         # Per-subscriber queue + strand
│   ├── subscriber_session.cpp
│   ├── thread_pool.hpp                # Fixed-size worker pool
│   ├── thread_pool.cpp
│   ├── topic_registry.hpp             # Sharded hash map (16 shards)
│   ├── topic_registry.cpp
│   ├── bus_impl.hpp                   # BusImpl orchestrator
│   ├── bus_impl.cpp
│   ├── token_impl.hpp                 # Token implementation details
│   ├── bus.cpp                        # Public Bus delegates to pImpl
│   └── token.cpp                      # Token RAII destructor
│
├── tests/                             # TEST SUITE
│   ├── CMakeLists.txt                 # Google Test setup + coverage target
│   ├── unit/
│   │   ├── test_bus_construction.cpp  # Bus lifecycle tests
│   │   ├── test_publish_subscribe.cpp # Basic pub/sub tests
│   │   ├── test_type_safety.cpp       # Type validation tests
│   │   ├── test_retained_messages.cpp # Latch behavior tests
│   │   ├── test_subscription_token.cpp# RAII semantics tests
│   │   ├── test_strand_ordering.cpp   # FIFO guarantee tests
│   │   ├── test_thread_pool.cpp       # Worker management tests
│   │   ├── test_sharded_registry.cpp  # Concurrent access tests
│   │   └── test_exceptions.cpp        # Error handling tests
│   └── integration/
│       └── test_scenarios.cpp         # End-to-end workflows
│
├── examples/                          # USAGE EXAMPLES
│   ├── CMakeLists.txt                 # Example build config
│   ├── basic_usage.cpp                # Singleton usage patterns
│   └── custom_bus.cpp                 # BusOptions configurations
│
└── docs/                              # DOCUMENTATION
    ├── ARCHITECTURE.md                # Formal design specification
    └── AIContext.md                   # This file
```

**Total: 32 files**

---

## 4. Public API Summary

### `nexus::Bus`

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

### `nexus::BusOptions`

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

### `nexus::SubscriptionToken`

```cpp
class SubscriptionToken {
public:
    ~SubscriptionToken();  // Automatically unsubscribes

    bool valid() const noexcept;
    std::uint64_t id() const noexcept;
    const std::string& topic() const noexcept;

    void unsubscribe();
    void release() noexcept;  // Intentional leak

    // Move-only semantics
    SubscriptionToken(SubscriptionToken&&) noexcept;
    SubscriptionToken& operator=(SubscriptionToken&&) noexcept;
};
```

### Exception Hierarchy

```cpp
nexus::NexusException (base)
├── nexus::TypeMismatchError    // Topic type conflict
├── nexus::InvalidOperationError // Invalid state/operation
└── nexus::SubscriptionError     // Subscription failures
```

---

## 5. Key Design Decisions

### PIMPL for ABI Stability

**Problem:** Exposing STL types in DLL headers causes MSVC C4251 and ABI instability.

**Solution:**
```cpp
// Public header (bus.hpp)
class NEXUS_API Bus {
    std::shared_ptr<BusImpl> pImpl_;  // Only pointer crosses DLL boundary
};

// Private implementation (bus_impl.hpp) - hidden from users
class BusImpl {
    TopicRegistry registry_;     // STL containers hidden
    ThreadPool threadPool_;
    // ...
};
```

### Strand Pattern for Ordering

Each `SubscriberSession` has:
- `std::queue<Envelope> queue_` — buffered messages
- `std::atomic<bool> is_busy_` — prevents concurrent callbacks

**Workflow:**
1. `enqueue()` adds message to queue
2. If `is_busy_` was false, submit `processAll()` to thread pool
3. Worker processes entire queue, then clears `is_busy_`
4. Guarantees FIFO order per subscriber, no global locks

### Deadlock Prevention

**Problem:** Recursive publish from callback could deadlock if locks held.

**Solution:** Lock released BEFORE callback dispatch:
```cpp
void BusImpl::publish(...) {
    {
        SharedLock lock(shardMutex);
        subscribers = copySubscriberList();  // Quick copy
    }  // Lock released HERE
    
    // Safe to call callbacks (may recursively publish)
    for (auto& session : subscribers) {
        session->enqueue(envelope);
    }
}
```

### Zero-Copy Memory Model

- Publisher allocates: `std::make_shared<const T>(data)`
- Payload wrapped in `shared_ptr<const void>` (type-erased)
- All subscribers receive same `shared_ptr` (no copying)
- `const` ensures immutability across threads

---

## 6. Build Commands

### Linux

```bash
mkdir build && cd build
cmake -DCMAKE_BUILD_TYPE=Release \
      -DNEXUS_BUILD_TESTS=ON \
      -DNEXUS_BUILD_EXAMPLES=ON \
      ..
cmake --build . --parallel
ctest --output-on-failure
```

### Windows (PowerShell)

```powershell
mkdir build
cd build
cmake -G "Visual Studio 17 2022" -A x64 `
      -DNEXUS_BUILD_TESTS=ON `
      -DNEXUS_BUILD_EXAMPLES=ON `
      ..
cmake --build . --config Release
ctest -C Release --output-on-failure
```

### Coverage (Linux)

```bash
cmake -DNEXUS_ENABLE_COVERAGE=ON ..
cmake --build .
ctest
cmake --build . --target coverage
# Report: coverage/index.html
```

### Sanitizers

```bash
cmake -DNEXUS_ENABLE_SANITIZERS=ON -DCMAKE_BUILD_TYPE=Debug ..
```

---

## 7. Test Coverage Matrix

| Test File | Coverage Area |
|-----------|---------------|
| `test_bus_construction.cpp` | Default/options construction, singleton, move semantics, destruction |
| `test_publish_subscribe.cpp` | Single/multiple subscribers, topic isolation, unsubscribe, types |
| `test_type_safety.cpp` | Type matching/mismatches, TypeMismatchError validation |
| `test_retained_messages.cpp` | Late subscriber latch, overwriting, clearing, disabled support |
| `test_subscription_token.cpp` | RAII unsubscribe, move semantics, validity, release() |
| `test_strand_ordering.cpp` | FIFO order, no concurrent self-callbacks, rapid publishes |
| `test_thread_pool.cpp` | Task execution, concurrency, shutdown, pending count |
| `test_sharded_registry.cpp` | Shard distribution, concurrent creation, type registration |
| `test_exceptions.cpp` | Exception hierarchy, inheritance, metadata |
| `test_scenarios.cpp` | Recursive publish, stress test, zombie prevention, pipelines |

**Target:** 100% line coverage, ≥95% branch coverage

---

## 8. Integration Methods

### Method 1: find_package (After Install)

```cmake
find_package(NexusPubSub REQUIRED)
target_link_libraries(my_app PRIVATE Nexus::nexus_core)
```

### Method 2: add_subdirectory (Vendored)

```cmake
set(NEXUS_BUILD_TESTS OFF CACHE BOOL "" FORCE)
add_subdirectory(external/NexusPubSub)
target_link_libraries(my_app PRIVATE Nexus::nexus_core)
```

### Method 3: FetchContent

```cmake
include(FetchContent)
FetchContent_Declare(NexusPubSub
    GIT_REPOSITORY https://github.com/your-org/NexusPubSub.git
    GIT_TAG v1.0.0)
FetchContent_MakeAvailable(NexusPubSub)
target_link_libraries(my_app PRIVATE Nexus::nexus_core)
```

---

## 9. Performance Tuning Guidelines

| Scenario | `thread_count` | `shard_count` |
|----------|----------------|---------------|
| CPU-bound callbacks | `hardware_concurrency()` | 16 |
| I/O-bound callbacks | `2 × hardware_concurrency()` | 32 |
| High contention | `hardware_concurrency()` | 64 |
| Single-threaded testing | 1 | 1 |

---

## 10. Implementation Status

✅ **COMPLETE** — All 32 files implemented:

- [x] 6 public headers (export, exceptions, options, token, bus, nexus)
- [x] 12 private implementation files
- [x] 4 CMake build files (root, src, tests, sanitizers, package config)
- [x] 9 unit test files
- [x] 1 integration test file
- [x] 2 usage examples + CMakeLists.txt
- [x] 2 configuration files (.gitignore, .clang-format)
- [x] 2 documentation files (README.md, ARCHITECTURE.md)

**Library is production-ready.**

---

## 11. Key Guarantees

| Guarantee | Mechanism |
|-----------|-----------|
| **No Deadlocks** | Locks released before callback dispatch |
| **FIFO per Subscriber** | Strand pattern with atomic `is_busy` |
| **No Zombies** | RAII `SubscriptionToken` destructor |
| **Type Safety** | `std::type_index` validation |
| **ABI Stability** | PIMPL hides all STL types |
| **Thread Safety** | Sharded registry + per-session queues |

---

*This context document captures the complete implementation state of NexusPubSub as of December 8, 2025.*
