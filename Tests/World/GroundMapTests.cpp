#include "World/GroundMap.h"

#include <glm/geometric.hpp>
#include <glm/trigonometric.hpp>
#include <glm/vec2.hpp>
#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <numbers>
#include <span>
#include <vector>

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
    TEST(GroundMapTests, RoadLeadsThroughSand)
    {
        GroundMap map(glm::vec2(40.0f));
        map.PaintSand(glm::vec2(0.0f), glm::vec2(15.0f, 15.0f), 0.0f);
        constexpr std::array Points{glm::vec2(-20.0f, 0.0f), glm::vec2(20.0f, 0.0f)};

        map.PaintRoad(Points, 4.0f, false);

        EXPECT_FLOAT_EQ(map.Read(glm::vec2(0.0f)).sand, 0.0f);
        EXPECT_FLOAT_EQ(map.Read(glm::vec2(0.0f)).dirt, 1.0f);
        EXPECT_FLOAT_EQ(map.Read(glm::vec2(0.0f, 6.0f)).sand, 1.0f);
    }

    TEST(GroundMapTests, SandIsATurnedEllipse)
    {
        GroundMap map(glm::vec2(40.0f, 20.0f));
        map.PaintSand(glm::vec2(0.0f), glm::vec2(15.0f, 4.0f), glm::radians(90.0f));

        EXPECT_EQ(ReadAmounts(map, glm::vec2(0.0f)), glm::ivec2(0, 255));
        EXPECT_EQ(ReadAmounts(map, glm::vec2(0.0f, 6.0f)), glm::ivec2(0, 255));
        EXPECT_EQ(ReadAmounts(map, glm::vec2(9.0f, 0.0f)), glm::ivec2(0));
    }

    TEST(GroundMapTests, DirtCanBeAnEllipseToo)
    {
        GroundMap map(glm::vec2(40.0f, 20.0f));
        map.PaintDirt(glm::vec2(0.0f), glm::vec2(15.0f, 4.0f), 0.0f);

        EXPECT_EQ(ReadAmounts(map, glm::vec2(6.0f, 0.0f)), glm::ivec2(255, 0));
        EXPECT_EQ(ReadAmounts(map, glm::vec2(0.0f, 7.0f)), glm::ivec2(0));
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

    TEST(GroundMapTests, BrookIsDugIntoTheGround)
    {
        constexpr std::array Points{glm::vec2(-15.0f, 0.0f), glm::vec2(15.0f, 0.0f)};
        GroundMap map(glm::vec2(40.0f, 20.0f));
        map.PaintSand(glm::vec2(0.0f), glm::vec2(5.0f, 5.0f), 0.0f);
        map.DigBrook(Points, 3.5f, {});

        EXPECT_NEAR(map.ReadHeight(glm::vec2(0.0f)), -0.35f, 0.01f);
        EXPECT_NEAR(map.ReadWaterDepth(glm::vec2(0.0f)), 0.25f, 0.01f);
        EXPECT_FLOAT_EQ(map.Read(glm::vec2(0.0f)).dirt, 1.0f); // The sand is washed away

        // The banks are dry.
        EXPECT_FLOAT_EQ(map.ReadHeight(glm::vec2(0.0f, 3.5f)), 0.0f);
        EXPECT_FLOAT_EQ(map.ReadWaterDepth(glm::vec2(0.0f, 3.5f)), 0.0f);
        EXPECT_FLOAT_EQ(map.ReadHeight(glm::vec2(500.0f)), 0.0f);
    }

    TEST(GroundMapTests, BrookHasPointsAtEqualDistances)
    {
        constexpr std::array Points{glm::vec2(-15.0f, 0.0f), glm::vec2(0.0f, 4.0f), glm::vec2(15.0f, 0.0f)};
        constexpr glm::vec2 Ford(0.0f, 4.0f);
        GroundMap map(glm::vec2(40.0f, 20.0f));
        map.DigBrook(Points, 3.5f, std::span(&Ford, 1));

        ASSERT_EQ(map.GetStreams().size(), 1);
        const std::vector<Renderer::WaterPoint>& points = map.GetStreams().front().points;
        ASSERT_GT(points.size(), 60);
        for (std::size_t index = 1; index < points.size(); ++index)
        {
            const glm::vec2 way = points[index].place - points[index - 1].place;
            EXPECT_NEAR(glm::length(way), 0.5f, 0.01f);
            EXPECT_NEAR(points[index].distance - points[index - 1].distance, 0.5f, 1e-4f);

            // The current goes to +X, so its right side is +Z, which is down on the screen.
            EXPECT_GT(points[index].across.y, 0.5f);
        }
        EXPECT_LT(points.front().ford, 0.01f);
        EXPECT_GT(points[points.size() / 2].ford, 0.9f);
    }

    TEST(GroundMapTests, OnlyStonesInTheWaterChangeTheCurrent)
    {
        constexpr std::array Points{glm::vec2(-15.0f, 0.0f), glm::vec2(15.0f, 0.0f)};
        GroundMap map(glm::vec2(40.0f, 20.0f));
        map.AddWaterStone(glm::vec2(0.0f), 0.5f); // There is no brook yet
        map.DigBrook(Points, 3.5f, {});
        map.AddWaterStone(glm::vec2(2.0f, 0.5f), 0.5f);
        map.AddWaterStone(glm::vec2(2.0f, 6.0f), 0.5f);

        ASSERT_EQ(map.GetStreams().front().stones.size(), 1);
        EXPECT_EQ(map.GetStreams().front().stones.front().place, glm::vec2(2.0f, 0.5f));
    }

    TEST(GroundMapTests, CurrentFollowsTheBrook)
    {
        constexpr std::array Points{glm::vec2(0.0f, 15.0f), glm::vec2(0.0f, -15.0f)};
        GroundMap map(glm::vec2(20.0f, 40.0f));
        map.DigBrook(Points, 3.5f, {});

        EXPECT_NEAR(map.ReadCurrent(glm::vec2(0.5f, 0.0f)).x, 0.0f, 1e-4f);
        EXPECT_LT(map.ReadCurrent(glm::vec2(0.5f, 0.0f)).y, -0.5f);
        EXPECT_EQ(map.ReadCurrent(glm::vec2(5.0f, 0.0f)), glm::vec2(0.0f));
    }

    TEST(GroundMapTests, OnlyTheRiverStopsTanks)
    {
        constexpr std::array Points{glm::vec2(0.0f, 15.0f), glm::vec2(0.0f, -15.0f)};
        GroundMap brook(glm::vec2(30.0f, 40.0f));
        brook.DigBrook(Points, 3.5f, {});
        EXPECT_TRUE(brook.CreateDeepWaterOutlines().empty());

        GroundMap river(glm::vec2(30.0f, 40.0f));
        river.DigRiver(Points, 7.0f);
        EXPECT_GT(river.ReadWaterDepth(glm::vec2(0.0f)), 1.0f);
        EXPECT_FLOAT_EQ(river.ReadWaterDepth(glm::vec2(5.0f, 0.0f)), 0.0f);

        const std::vector<std::vector<glm::vec2>> outlines = river.CreateDeepWaterOutlines();
        ASSERT_EQ(outlines.size(), 1);
        for (const glm::vec2& point : outlines.front())
            EXPECT_NEAR(std::abs(point.x), 3.2f, 0.01f);
    }

    TEST(GroundMapTests, BridgeLeadsOverTheRiver)
    {
        constexpr std::array Points{glm::vec2(0.0f, 15.0f), glm::vec2(0.0f, -15.0f)};
        GroundMap map(glm::vec2(30.0f, 40.0f));
        map.DigRiver(Points, 7.0f);
        const Bridge bridge{.place = glm::vec2(0.0f, 2.0f)};
        map.AddBridge(bridge);

        // Dry on its planks, but the river goes on below.
        EXPECT_FLOAT_EQ(map.ReadWaterDepth(bridge.place), 0.0f);
        EXPECT_LT(map.ReadHeight(bridge.place), -1.0f);
        EXPECT_FLOAT_EQ(map.ReadDrivingHeight(bridge.place), bridge.highHeight);
        EXPECT_NEAR(map.ReadDrivingHeight(glm::vec2(5.99f, 2.0f)), bridge.lowHeight, 0.001f);
        EXPECT_GT(map.ReadWaterDepth(glm::vec2(0.0f, 5.0f)), 1.0f);

        // One part of the river before the bridge and one behind it.
        const std::vector<std::vector<glm::vec2>> outlines = map.CreateDeepWaterOutlines();
        ASSERT_EQ(outlines.size(), 2);
        for (const std::vector<glm::vec2>& outline : outlines)
            for (const glm::vec2& point : outline)
                EXPECT_FALSE(map.IsOnBridge(point));
    }

    TEST(GroundMapTests, BridgeCanBeTurned)
    {
        GroundMap map(glm::vec2(30.0f));
        map.AddBridge(Bridge{.heading = std::numbers::pi_v<float> * 0.25f}); // To the upper right

        EXPECT_TRUE(map.IsOnBridge(glm::vec2(3.5f, -3.5f)));
        EXPECT_FALSE(map.IsOnBridge(glm::vec2(3.5f, 3.5f)));
    }
}
