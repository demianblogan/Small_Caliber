#include "Renderer/ScreenArea.h"

#include <glm/mat4x4.hpp>
#include <glm/vec3.hpp>
#include <gtest/gtest.h>

namespace SmallCaliber::Renderer
{
    namespace
    {
        constexpr Platform::WindowSize Size{.width = 200, .height = 100};
    }

    TEST(ScreenAreaTests, NothingNeedsNoPixels)
    {
        EXPECT_FALSE(ScreenArea().FindPixels(Size).has_value());
    }

    // Without a camera the picture shows the world from -1 to 1.
    TEST(ScreenAreaTests, CoversAllBalls)
    {
        ScreenArea area;
        area.Add(glm::mat4(1.0f), glm::vec3(-0.5f, 0.5f, 0.0f), 0.1f);
        const auto one = area.FindPixels(Size);
        area.Add(glm::mat4(1.0f), glm::vec3(0.5f, 0.0f, 0.0f), 0.1f);
        const auto both = area.FindPixels(Size);

        ASSERT_TRUE(one.has_value() && both.has_value());

        // Up in the world is up in the picture, where the numbers of the rows are small. With a margin of two pixels.
        EXPECT_NEAR(one->lowest.x, 38, 1);
        EXPECT_NEAR(one->highest.x, 62, 1);
        EXPECT_NEAR(one->lowest.y, 18, 1);
        EXPECT_NEAR(one->highest.y, 32, 1);
        EXPECT_NEAR(both->highest.x, 162, 1);
        EXPECT_NEAR(both->highest.y, 57, 1);
        EXPECT_EQ(both->lowest, one->lowest);
    }

    TEST(ScreenAreaTests, StaysInThePicture)
    {
        ScreenArea area;
        area.Add(glm::mat4(1.0f), glm::vec3(0.9f, 0.0f, 0.0f), 5.0f);

        EXPECT_EQ(area.FindPixels(Size), (ScreenArea::Rectangle{.lowest = glm::ivec2(0), .highest = glm::ivec2(200, 100)}));
    }

    TEST(ScreenAreaTests, LeavesOutWhatIsBesideOrBehind)
    {
        ScreenArea beside;
        beside.Add(glm::mat4(1.0f), glm::vec3(3.0f, 0.0f, 0.0f), 0.5f);
        EXPECT_FALSE(beside.FindPixels(Size).has_value());

        glm::mat4 perspective(1.0f);
        perspective[2][3] = 1.0f; // The distance is Z
        perspective[3][3] = 0.0f;
        ScreenArea behind;
        behind.Add(perspective, glm::vec3(0.0f, 0.0f, -5.0f), 1.0f);
        EXPECT_FALSE(behind.FindPixels(Size).has_value());

        behind.Add(perspective, glm::vec3(0.0f), 1.0f); // Around the camera
        EXPECT_TRUE(behind.FindPixels(Size).has_value());
    }
}
