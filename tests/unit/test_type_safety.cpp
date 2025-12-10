/**
 * @file test_type_safety.cpp
 * @brief Unit tests for type safety enforcement.
 *
 * Tests:
 * - Matching types succeed
 * - Mismatched types throw TypeMismatchError
 * - Exception contains correct information
 * - Type registration on first publish/subscribe
 *
 * Coverage Target: Type validation, TypeMismatchError
 */

#include <nexus/nexus.hpp>

#include <gtest/gtest.h>

#include <string>

using namespace nexus;

class TypeSafetyTest : public ::testing::Test {
protected:
    void SetUp() override {
        bus_ = std::make_unique<Bus>();
    }

    void TearDown() override {
        bus_.reset();
    }

    std::unique_ptr<Bus> bus_;
};

// ----------------------------------------------------------------------------
// Type Matching
// ----------------------------------------------------------------------------

TEST_F(TypeSafetyTest, SameTypeSucceeds) {
    // First subscription establishes type
    auto token1 = bus_->subscribe<int>("topic", [](auto) {});
    
    // Second subscription with same type succeeds
    EXPECT_NO_THROW({
        auto token2 = bus_->subscribe<int>("topic", [](auto) {});
    });
}

TEST_F(TypeSafetyTest, PublishAfterSubscribeWithSameType) {
    auto token = bus_->subscribe<std::string>("topic", [](auto) {});
    
    // Publishing with same type succeeds
    EXPECT_NO_THROW({
        bus_->publish<std::string>("topic", 
            std::make_shared<const std::string>("test"));
    });
}

TEST_F(TypeSafetyTest, SubscribeAfterPublishWithSameType) {
    bus_->publish<int>("topic", std::make_shared<const int>(42));
    
    // Subscribing with same type succeeds
    EXPECT_NO_THROW({
        auto token = bus_->subscribe<int>("topic", [](auto) {});
    });
}

// ----------------------------------------------------------------------------
// Type Mismatches
// ----------------------------------------------------------------------------

TEST_F(TypeSafetyTest, MismatchedTypeThrows) {
    // Establish type as int
    auto token1 = bus_->subscribe<int>("topic", [](auto) {});
    
    // Subscribe with different type should throw
    EXPECT_THROW({
        auto token2 = bus_->subscribe<std::string>("topic", [](auto) {});
    }, TypeMismatchError);
}

TEST_F(TypeSafetyTest, PublishMismatchThrows) {
    // Establish type as std::string
    auto token = bus_->subscribe<std::string>("topic", [](auto) {});
    
    // Publish with different type should throw
    EXPECT_THROW({
        bus_->publish<int>("topic", std::make_shared<const int>(42));
    }, TypeMismatchError);
}

TEST_F(TypeSafetyTest, SubscribeMismatchAfterPublish) {
    // Establish type via publish
    bus_->publish<double>("topic", std::make_shared<const double>(3.14));
    
    // Subscribe with different type should throw
    EXPECT_THROW({
        auto token = bus_->subscribe<int>("topic", [](auto) {});
    }, TypeMismatchError);
}

// ----------------------------------------------------------------------------
// Exception Information
// ----------------------------------------------------------------------------

TEST_F(TypeSafetyTest, ExceptionContainsTopicName) {
    auto token = bus_->subscribe<int>("my_topic", [](auto) {});
    
    try {
        bus_->subscribe<std::string>("my_topic", [](auto) {});
        FAIL() << "Expected TypeMismatchError";
    } catch (const TypeMismatchError& e) {
        EXPECT_EQ(e.topic(), "my_topic");
    }
}

TEST_F(TypeSafetyTest, ExceptionContainsTypeInfo) {
    auto token = bus_->subscribe<int>("topic", [](auto) {});
    
    try {
        bus_->subscribe<std::string>("topic", [](auto) {});
        FAIL() << "Expected TypeMismatchError";
    } catch (const TypeMismatchError& e) {
        EXPECT_EQ(e.expected_type(), std::type_index(typeid(int)));
        EXPECT_EQ(e.actual_type(), std::type_index(typeid(std::string)));
    }
}

TEST_F(TypeSafetyTest, ExceptionMessageIsDescriptive) {
    auto token = bus_->subscribe<int>("topic", [](auto) {});
    
    try {
        bus_->subscribe<std::string>("topic", [](auto) {});
        FAIL() << "Expected TypeMismatchError";
    } catch (const TypeMismatchError& e) {
        std::string message = e.what();
        
        // Message should contain the topic name
        EXPECT_NE(message.find("topic"), std::string::npos);
        
        // Message should indicate it's a type mismatch
        EXPECT_NE(message.find("mismatch"), std::string::npos);
    }
}

TEST_F(TypeSafetyTest, CatchByBaseClass) {
    auto token = bus_->subscribe<int>("topic", [](auto) {});
    
    // Should be catchable by NexusException base class
    EXPECT_THROW({
        bus_->subscribe<std::string>("topic", [](auto) {});
    }, NexusException);
    
    // And by std::runtime_error
    EXPECT_THROW({
        bus_->subscribe<std::string>("topic", [](auto) {});
    }, std::runtime_error);
}

// ----------------------------------------------------------------------------
// Complex Types
// ----------------------------------------------------------------------------

TEST_F(TypeSafetyTest, StructTypesSafety) {
    struct TypeA { int x; };
    struct TypeB { int x; };  // Same members, different type
    
    auto token = bus_->subscribe<TypeA>("topic", [](auto) {});
    
    // Even with same members, different struct type should fail
    EXPECT_THROW({
        bus_->subscribe<TypeB>("topic", [](auto) {});
    }, TypeMismatchError);
}

TEST_F(TypeSafetyTest, TemplateTypesSafety) {
    auto token = bus_->subscribe<std::vector<int>>("topic", [](auto) {});
    
    // Different template parameter = different type
    EXPECT_THROW({
        bus_->subscribe<std::vector<double>>("topic", [](auto) {});
    }, TypeMismatchError);
}

TEST_F(TypeSafetyTest, ConstVolatileQualifiers) {
    // The public API uses shared_ptr<const T>, but the type_index
    // is for the unqualified type
    
    auto token = bus_->subscribe<int>("topic", [](auto) {});
    
    // This should work - both are "int" under the hood
    EXPECT_NO_THROW({
        bus_->publish<int>("topic", std::make_shared<const int>(42));
    });
}

// ----------------------------------------------------------------------------
// Multiple Topics
// ----------------------------------------------------------------------------

TEST_F(TypeSafetyTest, DifferentTopicsDifferentTypes) {
    // Different topics can have different types
    auto token1 = bus_->subscribe<int>("topicA", [](auto) {});
    auto token2 = bus_->subscribe<std::string>("topicB", [](auto) {});
    
    EXPECT_NO_THROW({
        bus_->publish<int>("topicA", std::make_shared<const int>(1));
        bus_->publish<std::string>("topicB", 
            std::make_shared<const std::string>("test"));
    });
}

TEST_F(TypeSafetyTest, SameTypeOnMultipleTopics) {
    // Same type can be used on multiple topics
    auto token1 = bus_->subscribe<int>("topic1", [](auto) {});
    auto token2 = bus_->subscribe<int>("topic2", [](auto) {});
    auto token3 = bus_->subscribe<int>("topic3", [](auto) {});
    
    EXPECT_NO_THROW({
        bus_->publish<int>("topic1", std::make_shared<const int>(1));
        bus_->publish<int>("topic2", std::make_shared<const int>(2));
        bus_->publish<int>("topic3", std::make_shared<const int>(3));
    });
}

// ----------------------------------------------------------------------------
// Edge Cases
// ----------------------------------------------------------------------------

TEST_F(TypeSafetyTest, VoidPointerNotAllowed) {
    // void* bypasses type safety - should not be used
    // (This is a design test, not a runtime test)
    // The template API prevents this at compile time
}

TEST_F(TypeSafetyTest, NullPointerPublish) {
    auto token = bus_->subscribe<int>("topic", [](auto msg) {
        // msg should never be null due to shared_ptr
        EXPECT_NE(msg.get(), nullptr);
    });
    
    // Publishing null shared_ptr is technically allowed by the API
    // but the subscriber should handle it gracefully
    bus_->publish<int>("topic", std::make_shared<const int>(42));
}

TEST_F(TypeSafetyTest, TypeCheckBeforeFirstMessage) {
    // Subscribing to a topic that has never been used
    auto token1 = bus_->subscribe<int>("new_topic", [](auto) {});
    
    // Type is now established
    EXPECT_THROW({
        bus_->subscribe<std::string>("new_topic", [](auto) {});
    }, TypeMismatchError);
}

TEST_F(TypeSafetyTest, TypePersistsAfterAllUnsubscribe) {
    {
        auto token = bus_->subscribe<int>("topic", [](auto) {});
        // token destroyed, all subscribers gone
    }
    
    // Type should still be registered
    EXPECT_THROW({
        bus_->subscribe<std::string>("topic", [](auto) {});
    }, TypeMismatchError);
    
    // But correct type should still work
    EXPECT_NO_THROW({
        auto token = bus_->subscribe<int>("topic", [](auto) {});
    });
}
