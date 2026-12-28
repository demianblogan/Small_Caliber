#include "Renderer/WaterData.h"

#include <gtest/gtest.h>

#include <cstddef>

namespace SmallCaliber::Renderer
{
    namespace
    {
        constexpr std::size_t RowsPerSegment = 4;

        // 20 m along +X with a point at every meter.
        WaterStream CreateStream()
        {
            WaterStream stream{.points = {}, .stones = {}, .halfWidth = 2.0f, .speed = 0.5f};
            for (int index = 0; index <= 20; ++index)
            {
                const auto distance = static_cast<float>(index);
                stream.points.push_back(WaterPoint{
                    .place = glm::vec2(distance + 100.0f, 7.0f), .across = glm::vec2(0.0f, 1.0f), .distance = distance});
            }

            return stream;
        }
    }

    TEST(WaterDataTests, SegmentLiesBetweenTwoPoints)
    {
        const WaterStream stream = CreateStream();
        const WaterRows water = CreateWaterRows(std::span(&stream, 1));

        ASSERT_EQ(water.segmentCount, 20);
        ASSERT_EQ(water.rows.size(), 20 * RowsPerSegment);
        EXPECT_EQ(water.rows[3 * RowsPerSegment], glm::vec4(103.0f, 7.0f, 0.0f, 1.0f));
        EXPECT_EQ(water.rows[3 * RowsPerSegment + 1], glm::vec4(104.0f, 7.0f, 0.0f, 1.0f));
        EXPECT_EQ(water.rows[3 * RowsPerSegment + 2].x, 3.0f);
        EXPECT_EQ(water.rows[3 * RowsPerSegment + 2].y, 4.0f);
        EXPECT_EQ(water.rows[3 * RowsPerSegment + 3], glm::vec4(0.0f, 0.0f, 0.5f, 2.0f));
    }

    TEST(WaterDataTests, OnlyWaterNearAStoneKnowsIt)
    {
        WaterStream stream = CreateStream();
        stream.stones.push_back(WaterStone{.place = glm::vec2(110.0f, 6.5f), .radius = 0.5f});
        const WaterRows water = CreateWaterRows(std::span(&stream, 1));

        // Its foam drifts much farther down the stream than up.
        for (std::size_t segment = 0; segment < water.segmentCount; ++segment)
        {
            const glm::vec4 numbers = water.rows[segment * RowsPerSegment + 2];
            EXPECT_EQ(numbers.w, segment >= 8 && segment <= 13 ? 1.0f : 0.0f) << segment;
            if (numbers.w == 0.0f)
                continue;

            const glm::vec4 stone = water.rows.at(static_cast<std::size_t>(numbers.z));
            EXPECT_NEAR(stone.x, 10.0f, 1e-4f);
            EXPECT_NEAR(stone.y, -0.5f, 1e-4f);
            EXPECT_EQ(stone.z, 0.5f);
        }
    }

    TEST(WaterDataTests, NoWaterWithoutStreams)
    {
        EXPECT_EQ(CreateWaterRows({}).segmentCount, 0);
    }
}
