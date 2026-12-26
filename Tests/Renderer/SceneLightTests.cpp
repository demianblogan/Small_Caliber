#include "Renderer/SceneLight.h"

#include <glm/geometric.hpp>
#include <gtest/gtest.h>

#include <cmath>

namespace SmallCaliber::Renderer
{
    namespace
    {
        constexpr float Tolerance = 1e-5f;

        void ExpectNear(const glm::vec3& actual, const glm::vec3& expected)
        {
            EXPECT_NEAR(actual.x, expected.x, Tolerance);
            EXPECT_NEAR(actual.y, expected.y, Tolerance);
            EXPECT_NEAR(actual.z, expected.z, Tolerance);
        }
    }

    TEST(SceneLightTests, HeadingIsLikeOnACompass)
    {
        const float half = std::sqrt(0.5f);

        ExpectNear(CalculateDirectionToSun({.heightInDegrees = 45.0f, .headingInDegrees = 0.0f}), {0.0f, half, -half});
        ExpectNear(CalculateDirectionToSun({.heightInDegrees = 45.0f, .headingInDegrees = 90.0f}), {half, half, 0.0f});
        ExpectNear(CalculateDirectionToSun({.heightInDegrees = 45.0f, .headingInDegrees = 180.0f}), {0.0f, half, half});
        ExpectNear(CalculateDirectionToSun({.heightInDegrees = 45.0f, .headingInDegrees = 270.0f}), {-half, half, 0.0f});
    }

    TEST(SceneLightTests, HighestSunIsStraightAbove)
    {
        ExpectNear(CalculateDirectionToSun({.heightInDegrees = 90.0f, .headingInDegrees = 128.0f}), {0.0f, 1.0f, 0.0f});
    }

    TEST(SceneLightTests, CloudsMoveSlowlyAndEvenly)
    {
        const glm::vec2 start = CalculateCloudOffset(0.0);
        const glm::vec2 later = CalculateCloudOffset(10.0);

        EXPECT_EQ(start, glm::vec2(0.0f));
        EXPECT_NEAR(glm::length(later), 15.0f, 1.0f);
        EXPECT_NEAR(glm::length(CalculateCloudOffset(20.0) - later * 2.0f), 0.0f, 1e-3f);
    }

    TEST(SceneLightTests, CloudsStayExactInALongGame)
    {
        // Eight hours, and one frame more.
        const glm::vec2 before = CalculateCloudOffset(28800.0);
        const glm::vec2 after = CalculateCloudOffset(28800.0 + 1.0 / 60.0);

        EXPECT_LT(before.x, CloudPatternSize);
        EXPECT_LT(before.y, CloudPatternSize);
        EXPECT_NEAR(glm::length(after - before), 0.025f, 0.002f);
    }

    TEST(SceneLightTests, SunStaysOverTheHorizon)
    {
        const glm::vec3 lowest = CalculateDirectionToSun({.heightInDegrees = SunLight::MinHeightInDegrees});

        EXPECT_GT(lowest.y, 0.0f);
        ExpectNear(CalculateDirectionToSun({.heightInDegrees = -30.0f}), lowest);
        EXPECT_NEAR(glm::length(lowest), 1.0f, Tolerance);
    }
}
