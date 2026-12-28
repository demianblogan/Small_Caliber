#include "World/GroundMap.h"

#include <glm/trigonometric.hpp>
#include <glm/vec2.hpp>
#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cstddef>

namespace SmallCaliber::World
{
    namespace
    {
        // The amounts of earth and sand at a place, from 0 to 255.
        glm::ivec2 ReadAmounts(const GroundMap& map, glm::vec2 place)
        {
            const Renderer::ImageData& image = map.GetImage();
            const glm::ivec2 pixel((place / map.GetSize() + 0.5f) * glm::vec2(image.width, image.height));
            const std::size_t offset = static_cast<std::size_t>(pixel.y * image.width + pixel.x) * 4;

            return glm::ivec2(std::to_integer<int>(image.pixels.at(offset)),
                              std::to_integer<int>(image.pixels.at(offset + 1)));
        }
    }

    TEST(GroundMapTests, MeadowIsEverywhereAtFirst)
    {
        const GroundMap map(glm::vec2(20.0f, 10.0f));

        EXPECT_EQ(map.GetImage().width, 160);
        EXPECT_EQ(map.GetImage().height, 80);
        for (const std::byte value : map.GetImage().pixels)
            ASSERT_EQ(value, std::byte{0});
    }

    TEST(GroundMapTests, RoadLeadsThroughItsPoints)
    {
        constexpr std::array Points{glm::vec2(-15.0f, -6.0f), glm::vec2(0.0f, 5.0f), glm::vec2(15.0f, -6.0f)};
        GroundMap map(glm::vec2(40.0f, 20.0f));
        map.PaintRoad(Points, 4.0f, false);

        for (const glm::vec2& point : Points)
            EXPECT_EQ(ReadAmounts(map, point), glm::ivec2(255, 0));
        EXPECT_EQ(ReadAmounts(map, glm::vec2(0.0f, -6.0f)), glm::ivec2(0));
        EXPECT_EQ(ReadAmounts(map, glm::vec2(0.0f, 9.0f)), glm::ivec2(0));
    }

    TEST(GroundMapTests, GrassIsLeftInTheMiddleOfARoad)
    {
        constexpr std::array Points{glm::vec2(-30.0f, 0.0f), glm::vec2(30.0f, 0.0f)};
        GroundMap map(glm::vec2(40.0f, 20.0f));
        map.PaintRoad(Points, 4.4f, true);

        int middle = 255;
        for (float z = -0.5f; z <= 0.5f; z += 0.125f)
            middle = std::min(middle, ReadAmounts(map, glm::vec2(0.0f, z)).x);

        EXPECT_LT(middle, 100);
    }

    TEST(GroundMapTests, SecondRoadLeavesTheFirstOne)
    {
        constexpr std::array First{glm::vec2(-15.0f, 0.0f), glm::vec2(15.0f, 0.0f)};
        constexpr std::array Second{glm::vec2(0.0f, -9.0f), glm::vec2(0.0f, 9.0f)};
        GroundMap map(glm::vec2(40.0f, 20.0f));
        map.PaintRoad(First, 4.0f, false);
        map.PaintRoad(Second, 4.0f, false);

        EXPECT_EQ(ReadAmounts(map, glm::vec2(-10.0f, 0.0f)).x, 255);
        EXPECT_EQ(ReadAmounts(map, glm::vec2(0.0f, 7.0f)).x, 255);
    }

    // Partly outside of the map, which must not matter.
    TEST(GroundMapTests, SandIsATurnedEllipse)
    {
        GroundMap map(glm::vec2(40.0f, 20.0f));
        map.PaintSand(glm::vec2(0.0f), glm::vec2(15.0f, 4.0f), glm::radians(90.0f));

        EXPECT_EQ(ReadAmounts(map, glm::vec2(0.0f)), glm::ivec2(0, 255));
        EXPECT_EQ(ReadAmounts(map, glm::vec2(0.0f, 6.0f)), glm::ivec2(0, 255));
        EXPECT_EQ(ReadAmounts(map, glm::vec2(9.0f, 0.0f)), glm::ivec2(0));
    }

    TEST(GroundMapTests, ReadsWhatLiesAtAPlace)
    {
        constexpr std::array Points{glm::vec2(-15.0f, 0.0f), glm::vec2(15.0f, 0.0f)};
        GroundMap map(glm::vec2(40.0f, 20.0f));
        map.PaintRoad(Points, 6.0f, false);
        map.PaintSand(glm::vec2(8.0f, 0.0f), glm::vec2(5.0f, 5.0f), 0.0f);

        EXPECT_FLOAT_EQ(map.Read(glm::vec2(-8.0f, 0.0f)).dirt, 1.0f);
        EXPECT_FLOAT_EQ(map.Read(glm::vec2(-8.0f, 0.0f)).sand, 0.0f);
        EXPECT_FLOAT_EQ(map.Read(glm::vec2(-8.0f, 9.0f)).dirt, 0.0f);

        // Sand covers the road.
        EXPECT_FLOAT_EQ(map.Read(glm::vec2(8.0f, 0.0f)).sand, 1.0f);
        EXPECT_FLOAT_EQ(map.Read(glm::vec2(8.0f, 0.0f)).dirt, 0.0f);

        // Behind the edge the ground goes on.
        EXPECT_FLOAT_EQ(map.Read(glm::vec2(-8.0f, 500.0f)).dirt, 0.0f);
        EXPECT_FLOAT_EQ(map.Read(glm::vec2(-500.0f, -500.0f)).sand, 0.0f);
    }
}
