/**
 * @file export.hpp
 * @brief Symbol visibility macros for cross-platform shared library support.
 *
 * This header provides the NEXUS_API macro which handles symbol visibility
 * for both Windows (DLL) and Unix (shared object) builds.
 *
 * @copyright Copyright (c) 2024 NexusPubSub Contributors
 * @license MIT License
 */

#pragma once

/**
 * @def NEXUS_API
 * @brief Export/Import macro for shared library symbols.
 *
 * When building the library (NEXUS_BUILD_LIB defined):
 *   - Windows: __declspec(dllexport)
 *   - Unix: __attribute__((visibility("default")))
 *
 * When using the library:
 *   - Windows: __declspec(dllimport)
 *   - Unix: (empty - visibility is handled at link time)
 */

#if defined(_WIN32) || defined(_WIN64)
    // Windows platform
    #if defined(NEXUS_BUILD_LIB)
        // Building the library - export symbols
        #define NEXUS_API __declspec(dllexport)
    #else
        // Using the library - import symbols
        #define NEXUS_API __declspec(dllimport)
    #endif

    // Disable C4251 warning for STL types in DLL interface
    // We use PIMPL to hide these, but this pragma helps for edge cases
    #pragma warning(disable : 4251)
    #pragma warning(disable : 4275)

#elif defined(__GNUC__) || defined(__clang__)
    // GCC/Clang on Unix-like systems
    #if defined(NEXUS_BUILD_LIB)
        #define NEXUS_API __attribute__((visibility("default")))
    #else
        #define NEXUS_API
    #endif

#else
    // Unknown compiler - no special visibility handling
    #define NEXUS_API
#endif

/**
 * @def NEXUS_LOCAL
 * @brief Macro for symbols that should NOT be exported.
 *
 * Use this for internal implementation details that must remain
 * private to the library.
 */
#if defined(_WIN32) || defined(_WIN64)
    #define NEXUS_LOCAL
#elif defined(__GNUC__) || defined(__clang__)
    #define NEXUS_LOCAL __attribute__((visibility("hidden")))
#else
    #define NEXUS_LOCAL
#endif

/**
 * @def NEXUS_DEPRECATED
 * @brief Macro to mark APIs as deprecated.
 */
#if defined(_MSC_VER)
    #define NEXUS_DEPRECATED(msg) __declspec(deprecated(msg))
#elif defined(__GNUC__) || defined(__clang__)
    #define NEXUS_DEPRECATED(msg) __attribute__((deprecated(msg)))
#else
    #define NEXUS_DEPRECATED(msg)
#endif
