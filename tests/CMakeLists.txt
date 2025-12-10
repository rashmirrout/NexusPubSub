# ============================================================================
# NexusPubSub - Test Suite Build Configuration
# ============================================================================
#
# Builds comprehensive unit and integration tests using Google Test.
# Targets 100% code coverage.
#
# Copyright (c) 2024 NexusPubSub Contributors
# License: MIT
# ============================================================================

# ----------------------------------------------------------------------------
# Google Test Integration
# ----------------------------------------------------------------------------
include(FetchContent)

FetchContent_Declare(
    googletest
    GIT_REPOSITORY https://github.com/google/googletest.git
    GIT_TAG v1.14.0
    GIT_SHALLOW TRUE
)

# For Windows: Prevent overriding the parent project's compiler/linker settings
set(gtest_force_shared_crt ON CACHE BOOL "" FORCE)

FetchContent_MakeAvailable(googletest)

# Enable CMake's test runner
include(GoogleTest)

# ----------------------------------------------------------------------------
# Common test configuration
# ----------------------------------------------------------------------------
function(add_nexus_test TEST_NAME)
    add_executable(${TEST_NAME} ${ARGN})
    
    target_link_libraries(${TEST_NAME}
        PRIVATE
            Nexus::nexus_core
            GTest::gtest
            GTest::gtest_main
    )
    
    target_include_directories(${TEST_NAME}
        PRIVATE
            ${CMAKE_SOURCE_DIR}/src  # Access to internal headers for testing
    )
    
    # Discover tests
    gtest_discover_tests(${TEST_NAME}
        WORKING_DIRECTORY ${CMAKE_RUNTIME_OUTPUT_DIRECTORY}
        PROPERTIES
            TIMEOUT 30
    )
endfunction()

# ----------------------------------------------------------------------------
# Unit Tests
# ----------------------------------------------------------------------------
add_nexus_test(test_bus_construction unit/test_bus_construction.cpp)
add_nexus_test(test_publish_subscribe unit/test_publish_subscribe.cpp)
add_nexus_test(test_type_safety unit/test_type_safety.cpp)
add_nexus_test(test_retained_messages unit/test_retained_messages.cpp)
add_nexus_test(test_subscription_token unit/test_subscription_token.cpp)
add_nexus_test(test_strand_ordering unit/test_strand_ordering.cpp)
add_nexus_test(test_thread_pool unit/test_thread_pool.cpp)
add_nexus_test(test_sharded_registry unit/test_sharded_registry.cpp)
add_nexus_test(test_exceptions unit/test_exceptions.cpp)

# ----------------------------------------------------------------------------
# Integration Tests
# ----------------------------------------------------------------------------
add_nexus_test(test_scenarios integration/test_scenarios.cpp)

# ----------------------------------------------------------------------------
# Coverage Target (Linux/GCC/Clang only)
# ----------------------------------------------------------------------------
if(NEXUS_ENABLE_COVERAGE)
    if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
        find_program(LCOV_PATH lcov)
        find_program(GENHTML_PATH genhtml)
        
        if(LCOV_PATH AND GENHTML_PATH)
            add_custom_target(coverage
                COMMAND ${CMAKE_COMMAND} -E make_directory ${CMAKE_BINARY_DIR}/coverage
                
                # Reset coverage counters
                COMMAND ${LCOV_PATH} --directory . --zerocounters
                
                # Run tests
                COMMAND ${CMAKE_CTEST_COMMAND} --output-on-failure
                
                # Capture coverage data
                COMMAND ${LCOV_PATH}
                    --directory .
                    --capture
                    --output-file coverage.info
                
                # Remove unwanted files (system headers, tests, etc.)
                COMMAND ${LCOV_PATH}
                    --remove coverage.info
                    '/usr/*'
                    '*/tests/*'
                    '*/build/*'
                    '*/_deps/*'
                    --output-file coverage_filtered.info
                
                # Generate HTML report
                COMMAND ${GENHTML_PATH}
                    coverage_filtered.info
                    --output-directory ${CMAKE_BINARY_DIR}/coverage
                    --title "NexusPubSub Coverage Report"
                    --show-details
                    --legend
                
                COMMAND ${CMAKE_COMMAND} -E echo "Coverage report: ${CMAKE_BINARY_DIR}/coverage/index.html"
                
                WORKING_DIRECTORY ${CMAKE_BINARY_DIR}
                COMMENT "Generating code coverage report..."
            )
        else()
            message(STATUS "lcov or genhtml not found - coverage target disabled")
        endif()
    endif()
endif()

# ----------------------------------------------------------------------------
# Performance benchmarks (optional future addition)
# ----------------------------------------------------------------------------
# add_nexus_test(benchmark_throughput benchmarks/benchmark_throughput.cpp)
