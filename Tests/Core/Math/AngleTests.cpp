#include "Core/Math/Angle.h"

#include <glm/trigonometric.hpp>
#include <gtest/gtest.h>

namespace SmallCaliber::Core
{
    namespace
    {
        float CalculateTurnInDegrees(float from, float to)
        {
            return glm::degrees(CalculateTurn(glm::radians(from), glm::radians(to)));
        }
    }

    TEST(AngleTests, TurnTakesTheShortWay)
    {
        constexpr float Tolerance = 1e-3f;

        EXPECT_NEAR(CalculateTurnInDegrees(10.0f, 50.0f), 40.0f, Tolerance);
        EXPECT_NEAR(CalculateTurnInDegrees(170.0f, -170.0f), 20.0f, Tolerance);
        EXPECT_NEAR(CalculateTurnInDegrees(-170.0f, 170.0f), -20.0f, Tolerance);
        EXPECT_NEAR(CalculateTurnInDegrees(0.0f, 730.0f), 10.0f, Tolerance);
    }
}
