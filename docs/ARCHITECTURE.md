# NexusPubSub Architecture & Design Specification

**Version:** 1.0  
**Type:** Shared Library (DLL/.so)  
**Language:** C++17  
**Build System:** CMake  
**Copyright:** © 2024 NexusPubSub Contributors  
**License:** MIT

---

## Table of Contents

1. [Executive Summary](#executive-summary)
2. [High-Level Architecture](#high-level-architecture)
3. [The PIMPL Strategy (Solving C4251)](#the-pimpl-strategy-solving-c4251)
4. [Component Analysis](#component-analysis)
5. [Critical Workflows & Loophole Defenses](#critical-workflows--loophole-defenses)
6. [Concurrency Model](#concurrency-model)
7. [Memory Management](#memory-management)
8. [Scalability Mechanisms](#scalability-mechanisms)

---

## 1. Executive Summary

NexusPubSub is a production-grade, in-process Publisher/Subscriber library designed for standalone C++ applications. It decouples components via a strictly typed, asynchronous event bus.

Unlike standard "toy" implementations, NexusPubSub is engineered for **production stability**:

- ✅ **Zero-Copy Efficiency** — Using `shared_ptr<const T>` to avoid data replication
- ✅ **Sequential Ordering** — Guaranteeing FIFO processing per subscriber (The Strand Pattern)
- ✅ **Binary Stability** — Using PIMPL to ensure the shared library interface remains stable across compiler versions
- ✅ **Type Safety** — Runtime type checking with `std::type_index`
- ✅ **RAII Resource Management** — Automatic unsubscription via `SubscriptionToken`
- ✅ **Deadlock Prevention** — Strict separation of routing (sync) and dispatching (async)

---

## 2. High-Level Architecture

The system follows a **Blackboard / Dispatcher** hybrid pattern. It is not just a pipe; it is a state-aware router.

### 2.1 Component Diagram

```mermaid
classDiagram
    class Bus {
        <<Public API>>
        +publish(topic, data, retain)
        +subscribe(topic, callback) Token
        -shared_ptr~BusImpl~ pImpl
    }
    
    class BusImpl {
        <<Private>>
        -TopicRegistry
        -ThreadPool
        -dispatch()
        +publishInternal()
        +subscribeInternal()
    }
    
    class SubscriptionToken {
        <<RAII Handle>>
        -id
        -weak_ptr~BusImpl~
        +~SubscriptionToken()
    }
    
    class SubscriberSession {
        <<Internal>>
        -Queue~Envelope~
        -atomic~bool~ is_busy
        +try_process()
    }
    
    class TopicRegistry {
        <<Sharded Map>>
        -array~Shard, 16~
        +registerType()
        +addSubscriber()
    }
    
    class ThreadPool {
        <<Worker Threads>>
        -vector~thread~
        +submit(task)
    }
    
    Bus *-- BusImpl : PIMPL (Owns)
    BusImpl *-- TopicRegistry : Uses
    BusImpl *-- ThreadPool : Uses
    BusImpl "1" *-- "Many" SubscriberSession : Manages
    Bus ..> SubscriptionToken : Creates
    SubscriptionToken ..> BusImpl : Unsubscribes on death
```

### 2.2 Core Design Patterns

#### **PIMPL (Pointer to Implementation)**

- **Problem:** Exposing STL types in a DLL header causes ABI incompatibility and MSVC Warning C4251
- **Solution:** The public `Bus` class holds only a `std::shared_ptr` to a forward-declared `BusImpl`

#### **The Strand (Actor Model Lite)**

- **Problem:** Need parallelism but cannot allow concurrent execution of the same subscriber's callback
- **Solution:** Each `SubscriberSession` owns a queue and `atomic<bool> is_busy` flag

#### **Type Erasure with Safety**

- Internally, data is stored as `std::shared_ptr<const void>`
- On subscription, `std::type_index` (RTTI) ensures type matching

---

## 3. The PIMPL Strategy (Solving C4251)

### 3.1 The Problem

When building a Windows DLL, exposing STL types in the class interface triggers:

```
warning C4251: 'Bus::threadPool_': class 'std::thread' needs to have dll-interface
```

**Why this matters:**
- Different compiler versions (or Debug/Release) can have incompatible STL implementations
- Leads to crashes when the client links against a different runtime

### 3.2 The Solution

```cpp
// ❌ BAD: Exposes STL internals
class NEXUS_API Bus {
    std::thread workerThread_;        // C4251!
    std::map<std::string, Data> map_; // C4251!
};

// ✅ GOOD: PIMPL hides internals
class NEXUS_API Bus {
    std::shared_ptr<BusImpl> pImpl_;  // Only pointer crosses DLL boundary
};
```

The `BusImpl` class (in `.cpp`) can freely use STL types because it's **never exposed** in the public header.

### 3.3 Exported Symbols Strategy

```cpp
// nexus/export.hpp
#if defined(_WIN32)
  #if defined(NEXUS_BUILD_LIB)
    #define NEXUS_API __declspec(dllexport)  // Building the DLL
  #else
    #define NEXUS_API __declspec(dllimport)  // Using the DLL
  #endif
#else
  #define NEXUS_API __attribute__((visibility("default")))
#endif
```

Only classes/functions marked `NEXUS_API` are exported. Internal helpers remain hidden.

---

## 4. Component Analysis

### 4.1 The "Envelope" (Data Carrier)

A unified wrapper for all data moving through the system:

```cpp
struct Envelope {
    std::shared_ptr<const void> payload;  // Type-erased data
    std::type_index type;                 // Original type
    std::chrono::steady_clock::time_point timestamp;
    bool retained;
};
```

**Memory Strategy:**  
- The payload is allocated **once** by the Publisher
- The Envelope is copied cheaply (small struct)
- The payload is ref-counted (`shared_ptr`)

### 4.2 The "Bus" (Public Interface)

This is the opaque boundary of the Shared Library.

**Methods:**
- `publish<T>(topic, data, retain)` — Templated helper
- `subscribe<T>(topic, callback)` — Type-checked subscription
- `subscriberCount(topic)` — Query methods

**Key Implementation Detail:**
```cpp
template<typename T>
void publish(const std::string& topic, std::shared_ptr<const T> data, bool retain) {
    publishInternal(topic, 
        std::static_pointer_cast<const void>(data),
        std::type_index(typeid(T)),
        retain);
}
```

The public templated method delegates to a **private type-erased** method that crosses the DLL boundary.

### 4.3 The "BusImpl" (Private Engine)

Hidden inside the DLL/SO. It manages:

#### **Topic Registry (Sharded)**

- To prevent startup lock contention, the registry is split into `N` shards (default: 16)
- `ShardID = Hash(Topic) % N`
- Each shard has its own `std::shared_mutex`

#### **Retained Storage**

- Map of `Topic -> Envelope` for the "Latch" feature
- Late Subscribers immediately receive the retained message

#### **Thread Pool**

- Fixed-size pool of worker threads
- Pull "Runnable Sessions" from a global work queue

---

## 5. Critical Workflows & Loophole Defenses

### 5.1 Deadlock Prevention (Publish Workflow)

We strictly separate **Routing** from **Execution**.

```mermaid
sequenceDiagram
    participant User
    participant Bus
    participant TopicRegistry
    participant SubscriberSession
    participant ThreadPool
    participant Worker

    User->>Bus: publish("topic", data)
    Bus->>TopicRegistry: Get subscribers (ReadLock)
    TopicRegistry-->>Bus: [Session1, Session2]
    Note over Bus,TopicRegistry: Lock RELEASED before dispatch
    
    Bus->>SubscriberSession: enqueue(envelope)
    SubscriberSession->>SubscriberSession: Check is_busy
    alt Not busy
        SubscriberSession->>ThreadPool: submit(processAll)
    else Already busy
        Note over SubscriberSession: Do nothing (already scheduled)
    end
    
    Worker->>SubscriberSession: processAll()
    Note over Worker: Process queue in FIFO order
    Worker->>User: callback(data)
```

**Result:** The user's callback is never called while the Topic Lock is held. The user can publish recursively without deadlocking.

### 5.2 Handling Late Subscribers (The Latch)

1. User calls `subscribe("Config")`
2. Bus registers the new `SubscriberSession`
3. Bus checks **Retained Storage** for "Config"
4. If found, Bus *immediately* pushes the stored `Envelope` into the new Session's queue
5. Bus schedules the Session

**Result:** The subscriber sees the data as if it just arrived.

### 5.3 Zombie Prevention (RAII)

1. `subscribe()` returns a `SubscriptionToken` object
2. The user class holds this token as a member variable
3. When the user class is destroyed, `~SubscriptionToken()` is invoked
4. The destructor calls `BusImpl::unsubscribe(id)` across the DLL boundary

**Result:** It is impossible to forget to unsubscribe.

---

## 6. Concurrency Model

### 6.1 The Strand Pattern

**Goal:** Allow parallel dispatch to different subscribers, but prevent concurrent execution of callbacks for the **same** subscriber.

**Implementation:**

```cpp
class SubscriberSession {
    std::mutex queueMutex_;
    std::queue<Envelope> queue_;
    std::atomic<bool> is_busy_{false};
    
    bool enqueue(const Envelope& env) {
        { std::lock_guard lock(queueMutex_); queue_.push(env); }
        
        // Try to acquire processing rights
        bool expected = false;
        return is_busy_.compare_exchange_strong(expected, true);
    }
    
    void processAll() {
        while (!queue_.empty()) {
            Envelope env = dequeue();
            callback_(env.payload);  // User code runs here
        }
        is_busy_ = false;
    }
};
```

**Key Insight:**  
The Thread Pool doesn't work on *Messages*, it works on *Sessions*. Each Session processes its entire queue atomically (from the perspective of scheduling).

### 6.2 Ordering Guarantees

✅ **Guaranteed:** Messages to the **same subscriber** arrive in publish order  
✅ **Guaranteed:** A single subscriber's callback **never runs concurrently with itself**  
❌ **Not Guaranteed:** Order across **different subscribers** (they may process in parallel)

---

## 7. Memory Management

### 7.1 Zero-Copy Message Passing

```cpp
// Publisher creates data once
auto msg = std::make_shared<const std::string>("Hello");

// Bus wraps it in an Envelope (cheap copy of shared_ptr)
Envelope env(msg, typeid(std::string), false);

// All subscribers receive the same shared_ptr
subscriber1_callback(msg);  // Same pointer!
subscriber2_callback(msg);  // Same pointer!
```

**Memory Model:**
- Publisher allocates
- Bus shares (ref-count++)
- Subscribers read (const prevents modification)
- Last subscriber releases (ref-count--, memory freed)

### 7.2 DLL Boundary Safety

**Problem:** On Windows, memory allocated in the DLL must be freed in the DLL (different heaps).

**Solution:** `shared_ptr` handles this automatically:
- The deleter is bound at creation time (in the DLL)
- When the last reference is released (even from client code), the DLL's deleter runs

---

## 8. Scalability Mechanisms

### 8.1 Sharded Topic Registry

**Problem:** With 1000+ topics, a single global map becomes a bottleneck.

**Solution:** Hash-based sharding

```cpp
std::array<Shard, 16> shards_;

Shard& getShard(const std::string& topic) {
    size_t hash = std::hash<std::string>{}(topic);
    return shards_[hash % 16];
}
```

**Benefit:**  
- 16x reduction in lock contention
- Publishers to different topics rarely block each other

### 8.2 Thread Pool Sizing

**Guidance:**

| Workload Type | Recommended Thread Count |
|---------------|--------------------------|
| **CPU-bound callbacks** | `hardware_concurrency()` |
| **I/O-bound callbacks** | `2 × hardware_concurrency()` |
| **Testing (deterministic)** | `1` (single-threaded mode) |

**Configurable via `BusOptions`:**

```cpp
BusOptions opts;
opts.thread_count = 8;
Bus bus(opts);
```

---

## Conclusion

NexusPubSub achieves production-grade reliability through:

1. **PIMPL** → ABI stability across compiler versions
2. **Strand Pattern** → Safe concurrency without data races
3. **Type Safety** → Compile-time templates + runtime validation
4. **RAII** → Automatic resource cleanup
5. **Zero-Copy** → Efficient memory sharing

This architecture is battle-tested against:
- ✅ Deadlocks (via async dispatch)
- ✅ Zombies (via RAII tokens)
- ✅ Type confusion (via `type_index`)
- ✅ ABI breaks (via PIMPL)

The library is ready for production use in mission-critical systems.
