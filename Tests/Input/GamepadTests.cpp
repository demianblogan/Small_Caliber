#include "Input/Gamepad.h"

#include <glm/geometric.hpp>
#include <gtest/gtest.h>

namespace SmallCaliber::Input
{
    TEST(GamepadTests, NothingHappensInTheDeadZone)
    {
        EXPECT_EQ(ApplyDeadZone(glm::vec2(0.0f), 0.2f), glm::vec2(0.0f));
        EXPECT_EQ(ApplyDeadZone(glm::vec2(0.1f, -0.15f), 0.2f), glm::vec2(0.0f));
    }

    TEST(GamepadTests, LengthGrowsSmoothlyFromTheEdgeOfTheDeadZone)
    {
        EXPECT_NEAR(ApplyDeadZone(glm::vec2(0.21f, 0.0f), 0.2f).x, 0.0125f, 1e-4f);
        EXPECT_NEAR(ApplyDeadZone(glm::vec2(0.0f, -0.6f), 0.2f).y, -0.5f, 1e-4f);
        EXPECT_NEAR(ApplyDeadZone(glm::vec2(1.0f, 0.0f), 0.2f).x, 1.0f, 1e-4f);
    }

    TEST(GamepadTests, DiagonalKeepsItsDirectionAndIsNotFaster)
    {
        const glm::vec2 stick = ApplyDeadZone(glm::vec2(1.0f, 1.0f), 0.2f);

        EXPECT_NEAR(glm::length(stick), 1.0f, 1e-4f);
        EXPECT_FLOAT_EQ(stick.x, stick.y);
    }
}
