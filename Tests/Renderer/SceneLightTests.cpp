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

    TEST(SceneLightTests, SunStaysOverTheHorizon)
    {
        const glm::vec3 lowest = CalculateDirectionToSun({.heightInDegrees = SunLight::MinHeightInDegrees});

        EXPECT_GT(lowest.y, 0.0f);
        ExpectNear(CalculateDirectionToSun({.heightInDegrees = -30.0f}), lowest);
        EXPECT_NEAR(glm::length(lowest), 1.0f, Tolerance);
    }
}
