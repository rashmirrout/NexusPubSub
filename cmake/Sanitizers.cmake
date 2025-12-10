# ============================================================================
# NexusPubSub - Sanitizers Configuration
# ============================================================================
#
# Provides optional Address Sanitizer (ASan), Thread Sanitizer (TSan),
# and Undefined Behavior Sanitizer (UBSan) support.
#
# Copyright (c) 2024 NexusPubSub Contributors
# License: MIT
# ============================================================================

if(NEXUS_ENABLE_SANITIZERS)
    if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
        message(STATUS "Enabling sanitizers")

        # Check which sanitizers are available
        option(NEXUS_SANITIZER_ADDRESS "Enable Address Sanitizer" ON)
        option(NEXUS_SANITIZER_THREAD "Enable Thread Sanitizer" OFF)
        option(NEXUS_SANITIZER_UNDEFINED "Enable Undefined Behavior Sanitizer" ON)
        option(NEXUS_SANITIZER_LEAK "Enable Leak Sanitizer" OFF)

        set(SANITIZER_FLAGS "")

        # Note: ASan and TSan are mutually exclusive
        if(NEXUS_SANITIZER_ADDRESS AND NEXUS_SANITIZER_THREAD)
            message(WARNING "Address Sanitizer and Thread Sanitizer are mutually exclusive. Disabling TSan.")
            set(NEXUS_SANITIZER_THREAD OFF)
        endif()

        if(NEXUS_SANITIZER_ADDRESS)
            message(STATUS "  - Address Sanitizer: ON")
            set(SANITIZER_FLAGS "${SANITIZER_FLAGS} -fsanitize=address")
        endif()

        if(NEXUS_SANITIZER_THREAD)
            message(STATUS "  - Thread Sanitizer: ON")
            set(SANITIZER_FLAGS "${SANITIZER_FLAGS} -fsanitize=thread")
        endif()

        if(NEXUS_SANITIZER_UNDEFINED)
            message(STATUS "  - Undefined Behavior Sanitizer: ON")
            set(SANITIZER_FLAGS "${SANITIZER_FLAGS} -fsanitize=undefined")
        endif()

        if(NEXUS_SANITIZER_LEAK)
            message(STATUS "  - Leak Sanitizer: ON")
            set(SANITIZER_FLAGS "${SANITIZER_FLAGS} -fsanitize=leak")
        endif()

        if(SANITIZER_FLAGS)
            # Add flags to all targets
            set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} ${SANITIZER_FLAGS} -fno-omit-frame-pointer -g")
            set(CMAKE_C_FLAGS "${CMAKE_C_FLAGS} ${SANITIZER_FLAGS} -fno-omit-frame-pointer -g")
            set(CMAKE_EXE_LINKER_FLAGS "${CMAKE_EXE_LINKER_FLAGS} ${SANITIZER_FLAGS}")
            set(CMAKE_SHARED_LINKER_FLAGS "${CMAKE_SHARED_LINKER_FLAGS} ${SANITIZER_FLAGS}")
        endif()

    elseif(MSVC)
        message(STATUS "Enabling Address Sanitizer for MSVC")
        
        # MSVC ASan support (Visual Studio 2019 16.4+)
        add_compile_options(/fsanitize=address)
        add_link_options(/DEBUG)
        
        # MSVC doesn't support TSan or UBSan natively
        if(NEXUS_SANITIZER_THREAD)
            message(WARNING "Thread Sanitizer is not supported on MSVC")
        endif()
    else()
        message(WARNING "Sanitizers are not supported for this compiler: ${CMAKE_CXX_COMPILER_ID}")
    endif()
endif()
