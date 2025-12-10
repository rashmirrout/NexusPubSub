# ============================================================================
# NexusPubSub - Examples Build Configuration
# ============================================================================

add_executable(basic_usage basic_usage.cpp)
target_link_libraries(basic_usage PRIVATE Nexus::nexus_core)

add_executable(custom_bus custom_bus.cpp)
target_link_libraries(custom_bus PRIVATE Nexus::nexus_core)

# Set output directory
set_target_properties(basic_usage custom_bus
    PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin/examples
)
