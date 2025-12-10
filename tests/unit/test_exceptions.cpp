/**
 * @file test_exceptions.cpp
 * @brief Unit tests for exception hierarchy.
 *
 * Tests:
 * - Exception inheritance
 * - Exception messages
 * - Catching by base class
 *
 * Coverage Target: Exception types
 */

#include <nexus/exceptions.hpp>

#include <gtest/gtest.h>

using namespace nexus;

class ExceptionsTest : public ::testing::Test {};

// ----------------------------------------------------------------------------
// NexusException Base
// ----------------------------------------------------------------------------

TEST_F(ExceptionsTest, NexusExceptionConstruction) {
    NexusException ex("Test message");
    EXPECT_STREQ(ex.what(), "Test message");
}

TEST_F(ExceptionsTest, NexusExceptionInheritsFromRuntimeError) {
    NexusException ex("Test");
    
    EXPECT_NO_THROW({
        throw ex;
    });
    
    EXPECT_THROW({
        throw ex;
    }, std::runtime_error);
}

// ----------------------------------------------------------------------------
// TypeMismatchError
// ----------------------------------------------------------------------------

TEST_F(ExceptionsTest, TypeMismatchErrorConstruction) {
    TypeMismatchError ex(
        "my_topic",
        std::type_index(typeid(int)),
        std::type_index(typeid(std::string))
    );
    
    EXPECT_EQ(ex.topic(), "my_topic");
    EXPECT_EQ(ex.expected_type(), std::type_index(typeid(int)));
    EXPECT_EQ(ex.actual_type(), std::type_index(typeid(std::string)));
}

TEST_F(ExceptionsTest, TypeMismatchErrorMessage) {
    TypeMismatchError ex(
        "sensor_data",
        std::type_index(typeid(int)),
        std::type_index(typeid(double))
    );
    
    std::string message = ex.what();
    
    EXPECT_NE(message.find("sensor_data"), std::string::npos);
    EXPECT_NE(message.find("mismatch"), std::string::npos);
}

TEST_F(ExceptionsTest, TypeMismatchInheritsFromNexusException) {
    TypeMismatchError ex("topic", typeid(int), typeid(double));
    
    EXPECT_THROW({
        throw ex;
    }, NexusException);
}

// ----------------------------------------------------------------------------
// InvalidOperationError
// ----------------------------------------------------------------------------

TEST_F(ExceptionsTest, InvalidOperationErrorConstruction) {
    InvalidOperationError ex("Operation not allowed");
    EXPECT_STREQ(ex.what(), "Operation not allowed");
}

TEST_F(ExceptionsTest, InvalidOperationInheritsFromNexusException) {
    InvalidOperationError ex("Test");
    
    EXPECT_THROW({
        throw ex;
    }, NexusException);
}

// ----------------------------------------------------------------------------
// SubscriptionError
// ----------------------------------------------------------------------------

TEST_F(ExceptionsTest, SubscriptionErrorConstruction) {
    SubscriptionError ex("Subscription failed");
    EXPECT_STREQ(ex.what(), "Subscription failed");
}

TEST_F(ExceptionsTest, SubscriptionErrorInheritsFromNexusException) {
    SubscriptionError ex("Test");
    
    EXPECT_THROW({
        throw ex;
    }, NexusException);
}

// ----------------------------------------------------------------------------
// Polymorphic Catching
// ----------------------------------------------------------------------------

TEST_F(ExceptionsTest, CatchAllNexusExceptions) {
    int caughtCount = 0;
    
    try {
        throw TypeMismatchError("topic", typeid(int), typeid(double));
    } catch (const NexusException&) {
        ++caughtCount;
    }
    
    try {
        throw InvalidOperationError("test");
    } catch (const NexusException&) {
        ++caughtCount;
    }
    
    try {
        throw SubscriptionError("test");
    } catch (const NexusException&) {
        ++caughtCount;
    }
    
    EXPECT_EQ(caughtCount, 3);
}

TEST_F(ExceptionsTest, SpecificCatchBeforeGeneric) {
    bool caughtSpecific = false;
    bool caughtGeneric = false;
    
    try {
        throw TypeMismatchError("topic", typeid(int), typeid(double));
    } catch (const TypeMismatchError&) {
        caughtSpecific = true;
    } catch (const NexusException&) {
        caughtGeneric = true;
    }
    
    EXPECT_TRUE(caughtSpecific);
    EXPECT_FALSE(caughtGeneric);
}
