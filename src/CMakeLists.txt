# ============================================================================
# NexusPubSub - Core Library Build Configuration
# ============================================================================
#
# Builds the nexus_core shared library with proper export definitions.
#
# Copyright (c) 2024 NexusPubSub Contributors
# License: MIT
# ============================================================================

# ----------------------------------------------------------------------------
# Source files
# ----------------------------------------------------------------------------
set(NEXUS_SOURCES
    bus.cpp
    bus_impl.cpp
    token.cpp
    subscriber_session.cpp
    thread_pool.cpp
    topic_registry.cpp
)

set(NEXUS_PRIVATE_HEADERS
    bus_impl.hpp
    token_impl.hpp
    envelope.hpp
    subscriber_session.hpp
    thread_pool.hpp
    topic_registry.hpp
)

# ----------------------------------------------------------------------------
# Library Target
# ----------------------------------------------------------------------------
add_library(nexus_core SHARED ${NEXUS_SOURCES} ${NEXUS_PRIVATE_HEADERS})

# Add alias for use with add_subdirectory
add_library(Nexus::nexus_core ALIAS nexus_core)

# ----------------------------------------------------------------------------
# Compile Definitions
# ----------------------------------------------------------------------------
target_compile_definitions(nexus_core
    PRIVATE
        NEXUS_BUILD_LIB  # Enables dllexport on Windows
)

# ----------------------------------------------------------------------------
# Include Directories
# ----------------------------------------------------------------------------
target_include_directories(nexus_core
    PUBLIC
        $<BUILD_INTERFACE:${CMAKE_SOURCE_DIR}/include>
        $<INSTALL_INTERFACE:include>
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}
)

# ----------------------------------------------------------------------------
# C++ Standard
# ----------------------------------------------------------------------------
target_compile_features(nexus_core PUBLIC cxx_std_17)

# ----------------------------------------------------------------------------
# Platform-specific settings
# ----------------------------------------------------------------------------
if(WIN32)
    # Windows-specific settings
    set_target_properties(nexus_core PROPERTIES
        DEBUG_POSTFIX "_d"
        WINDOWS_EXPORT_ALL_SYMBOLS OFF  # We use explicit NEXUS_API exports
    )

    # Generate PDB for release builds
    target_compile_options(nexus_core PRIVATE
        $<$<CONFIG:Release>:/Zi>
    )
    target_link_options(nexus_core PRIVATE
        $<$<CONFIG:Release>:/DEBUG>
        $<$<CONFIG:Release>:/OPT:REF>
        $<$<CONFIG:Release>:/OPT:ICF>
    )
elseif(UNIX)
    # Unix-specific settings
    target_link_libraries(nexus_core PRIVATE pthread)
    
    # Use position-independent code
    set_target_properties(nexus_core PROPERTIES
        POSITION_INDEPENDENT_CODE ON
    )
endif()

# ----------------------------------------------------------------------------
# Library versioning
# ----------------------------------------------------------------------------
set_target_properties(nexus_core PROPERTIES
    VERSION ${PROJECT_VERSION}
    SOVERSION ${PROJECT_VERSION_MAJOR}
)

# ----------------------------------------------------------------------------
# Precompiled headers (optional, for faster builds)
# ----------------------------------------------------------------------------
if(CMAKE_VERSION VERSION_GREATER_EQUAL "3.16")
    target_precompile_headers(nexus_core
        PRIVATE
            <memory>
            <string>
            <vector>
            <queue>
            <mutex>
            <atomic>
            <functional>
            <thread>
            <condition_variable>
            <typeindex>
    )
endif()
