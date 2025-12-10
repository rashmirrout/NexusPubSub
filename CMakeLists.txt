# ============================================================================
# NexusPubSub - Production-Grade C++ Publisher/Subscriber Library
# ============================================================================
#
# Root CMakeLists.txt - Project configuration and subdirectory management
#
# Copyright (c) 2024 NexusPubSub Contributors
# License: MIT
# ============================================================================

cmake_minimum_required(VERSION 3.16)

# ----------------------------------------------------------------------------
# Project Definition
# ----------------------------------------------------------------------------
project(NexusPubSub
    VERSION 1.0.0
    DESCRIPTION "Production-grade C++ Publisher/Subscriber shared library"
    HOMEPAGE_URL "https://github.com/your-org/NexusPubSub"
    LANGUAGES CXX
)

# Prevent in-source builds
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_BINARY_DIR)
    message(FATAL_ERROR "In-source builds are not allowed. Please create a build directory.")
endif()

# ----------------------------------------------------------------------------
# Build Options
# ----------------------------------------------------------------------------
option(NEXUS_BUILD_TESTS "Build the test suite" ON)
option(NEXUS_BUILD_EXAMPLES "Build example programs" ON)
option(NEXUS_ENABLE_COVERAGE "Enable code coverage instrumentation" OFF)
option(NEXUS_ENABLE_SANITIZERS "Enable address/thread sanitizers" OFF)
option(NEXUS_INSTALL "Generate install targets" ON)

# ----------------------------------------------------------------------------
# Global Settings
# ----------------------------------------------------------------------------
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Export compile commands for IDE integration
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# Set default build type if not specified
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE "Release" CACHE STRING "Build type" FORCE)
    set_property(CACHE CMAKE_BUILD_TYPE PROPERTY STRINGS
        "Debug" "Release" "MinSizeRel" "RelWithDebInfo")
endif()

# Output directories
set(CMAKE_ARCHIVE_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/lib)
set(CMAKE_LIBRARY_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/lib)
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)

# ----------------------------------------------------------------------------
# Compiler-specific settings
# ----------------------------------------------------------------------------
if(MSVC)
    # MSVC settings
    add_compile_options(
        /W4           # Warning level 4
        /WX           # Treat warnings as errors
        /MP           # Multi-processor compilation
        /permissive-  # Strict conformance mode
        /Zc:__cplusplus  # Enable correct __cplusplus macro
    )
    add_compile_definitions(
        _CRT_SECURE_NO_WARNINGS
        _SCL_SECURE_NO_WARNINGS
        NOMINMAX      # Prevent Windows.h min/max macros
    )
elseif(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    # GCC/Clang settings
    add_compile_options(
        -Wall
        -Wextra
        -Wpedantic
        -Werror
        -Wconversion
        -Wsign-conversion
        -Wno-unused-parameter
    )
    
    # Default visibility to hidden (only NEXUS_API symbols exported)
    set(CMAKE_CXX_VISIBILITY_PRESET hidden)
    set(CMAKE_VISIBILITY_INLINES_HIDDEN ON)
endif()

# ----------------------------------------------------------------------------
# Sanitizers (optional)
# ----------------------------------------------------------------------------
include(cmake/Sanitizers.cmake)

# ----------------------------------------------------------------------------
# Coverage (optional)
# ----------------------------------------------------------------------------
if(NEXUS_ENABLE_COVERAGE)
    if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
        message(STATUS "Enabling code coverage instrumentation")
        add_compile_options(--coverage -fprofile-arcs -ftest-coverage)
        add_link_options(--coverage)
    else()
        message(WARNING "Code coverage is only supported with GCC/Clang")
    endif()
endif()

# ----------------------------------------------------------------------------
# Core Library
# ----------------------------------------------------------------------------
add_subdirectory(src)

# ----------------------------------------------------------------------------
# Tests (optional)
# ----------------------------------------------------------------------------
if(NEXUS_BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()

# ----------------------------------------------------------------------------
# Examples (optional)
# ----------------------------------------------------------------------------
if(NEXUS_BUILD_EXAMPLES)
    add_subdirectory(examples)
endif()

# ----------------------------------------------------------------------------
# Installation
# ----------------------------------------------------------------------------
if(NEXUS_INSTALL)
    include(GNUInstallDirs)
    include(CMakePackageConfigHelpers)

    # Install headers
    install(
        DIRECTORY include/
        DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}
        FILES_MATCHING PATTERN "*.hpp"
    )

    # Install library
    install(
        TARGETS nexus_core
        EXPORT NexusPubSubTargets
        LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
        ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR}
        RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
        INCLUDES DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}
    )

    # Export targets
    install(
        EXPORT NexusPubSubTargets
        FILE NexusPubSubTargets.cmake
        NAMESPACE Nexus::
        DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/NexusPubSub
    )

    # Create package config file
    configure_package_config_file(
        ${CMAKE_CURRENT_SOURCE_DIR}/cmake/NexusPubSubConfig.cmake.in
        ${CMAKE_CURRENT_BINARY_DIR}/NexusPubSubConfig.cmake
        INSTALL_DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/NexusPubSub
    )

    # Create version file
    write_basic_package_version_file(
        ${CMAKE_CURRENT_BINARY_DIR}/NexusPubSubConfigVersion.cmake
        VERSION ${PROJECT_VERSION}
        COMPATIBILITY SameMajorVersion
    )

    # Install config files
    install(
        FILES
            ${CMAKE_CURRENT_BINARY_DIR}/NexusPubSubConfig.cmake
            ${CMAKE_CURRENT_BINARY_DIR}/NexusPubSubConfigVersion.cmake
        DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/NexusPubSub
    )
endif()

# ----------------------------------------------------------------------------
# Summary
# ----------------------------------------------------------------------------
message(STATUS "")
message(STATUS "NexusPubSub Configuration Summary")
message(STATUS "================================")
message(STATUS "  Version:         ${PROJECT_VERSION}")
message(STATUS "  Build type:      ${CMAKE_BUILD_TYPE}")
message(STATUS "  C++ Standard:    ${CMAKE_CXX_STANDARD}")
message(STATUS "  Compiler:        ${CMAKE_CXX_COMPILER_ID} ${CMAKE_CXX_COMPILER_VERSION}")
message(STATUS "")
message(STATUS "  Build tests:     ${NEXUS_BUILD_TESTS}")
message(STATUS "  Build examples:  ${NEXUS_BUILD_EXAMPLES}")
message(STATUS "  Enable coverage: ${NEXUS_ENABLE_COVERAGE}")
message(STATUS "  Enable sanitizers: ${NEXUS_ENABLE_SANITIZERS}")
message(STATUS "  Install:         ${NEXUS_INSTALL}")
message(STATUS "")
