#include "Core/Files/TextFile.h"
#include "Gameplay/LevelBuilding.h"
#include "Gameplay/LevelFile.h"
#include "World/PaintedGround.h"

#include <glm/common.hpp>
#include <glm/geometric.hpp>
#include <glm/trigonometric.hpp>
#include <glm/vec2.hpp>
#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <filesystem>
#include <string>
#include <utility>
#include <vector>

namespace SmallCaliber::Gameplay
{
    namespace
    {
        // A square of 40 x 40 m with a brook from the left to the right edge.
        Level CreateLevelWithBrook()
        {
            Level level;
            level.border = {BorderCorner{{-20.0f, -20.0f}}, BorderCorner{{20.0f, -20.0f}}, BorderCorner{{20.0f, 20.0f}},
                            BorderCorner{{-20.0f, 20.0f}}};
            level.streams = {Stream{.points = {{-26.0f, 0.0f}, {-13.0f, 0.0f}, {0.0f, 0.0f}, {13.0f, 0.0f}, {26.0f, 0.0f}},
                                    .fords = {{0.0f, 0.0f}}}};

            return level;
        }

        // How far a place is from the edge of a block, which may be turned.
        float CalculateDistance(glm::vec2 place, const Block& block)
        {
            const float heading = glm::radians(block.headingInDegrees);
            const glm::vec2 way = place - glm::vec2(block.x, block.z);
            const glm::vec2 turned(way.x * std::cos(heading) - way.y * std::sin(heading),
                                   way.x * std::sin(heading) + way.y * std::cos(heading));
            const glm::vec2 outside = glm::abs(turned) - glm::vec2(block.size.x, block.size.z) * 0.5f;

            return std::max(outside.x, outside.y);
        }

        // From the middle of the thing to its farthest corner, at least that of a post.
        float CalculateReach(const PropPlace& prop)
        {
            float reach = 0.2f;
            for (const FootprintPart& part : GetFootprint(prop.kind))
                reach = std::max(reach, (glm::length(part.middle) + part.radius + glm::length(part.size) * 0.5f) * prop.scale);

            return reach;
        }
    }

    TEST(LevelBuildingTests, SizeContainsTheWholeBorder)
    {
        Level level;
        level.border = {BorderCorner{{-10.0f, -40.0f}}, BorderCorner{{30.0f, 5.0f}}, BorderCorner{{0.0f, 20.0f}}};

        const World::LevelSize size = CalculateLevelSize(level);

        EXPECT_FLOAT_EQ(size.width, 60.0f);
        EXPECT_FLOAT_EQ(size.depth, 80.0f);
    }

    TEST(LevelBuildingTests, StonesLieAtTheEdgeOfTheWaterButNotAtAFord)
    {
        Level level = CreateLevelWithBrook();

        const std::vector<PropPlace> stones = CollectProps(level);
        level.streams.front().hasEdgeStones = false;

        EXPECT_GT(stones.size(), 10u);
        for (const PropPlace& stone : stones)
        {
            EXPECT_NEAR(std::abs(stone.z), 1.75f, 0.5f);
            EXPECT_GT(std::abs(stone.x), 3.0f);
            EXPECT_LT(stone.scale, MinObstacleScale);
        }
        EXPECT_TRUE(CollectProps(level).empty());
    }

    TEST(LevelBuildingTests, GroundMapHasTheRoadsPatchesAndWater)
    {
        Level level = CreateLevelWithBrook();
        level.roads = {Road{.points = {{0.0f, -26.0f}, {0.0f, 26.0f}}, .hasGrassStrip = false}};
        level.patches = {GroundPatch{.kind = PatchKind::Sand, .place = {12.0f, 12.0f}, .radii = {4.0f, 4.0f}},
                         GroundPatch{.kind = PatchKind::Dirt, .place = {-12.0f, 12.0f}, .radii = {4.0f, 4.0f}}};

        const World::GroundMap map = CreateGroundMap(level, CollectProps(level));

        EXPECT_GT(map.GetSize().x, 40.0f);
        EXPECT_FLOAT_EQ(map.Read(glm::vec2(0.0f, 10.0f)).dirt, 1.0f);
        EXPECT_FLOAT_EQ(map.Read(glm::vec2(12.0f, 12.0f)).sand, 1.0f);
        EXPECT_FLOAT_EQ(map.Read(glm::vec2(-12.0f, 12.0f)).dirt, 1.0f);
        EXPECT_GT(map.ReadWaterDepth(glm::vec2(10.0f, 0.0f)), 0.2f);
    }

    TEST(LevelBuildingTests, PaintLiesOverThePatchesAndTheRoads)
    {
        Level level = CreateLevelWithBrook();
        level.streams.clear();
        level.roads = {Road{.points = {{0.0f, -26.0f}, {0.0f, 26.0f}}, .hasGrassStrip = false}};
        level.patches = {GroundPatch{.kind = PatchKind::Sand, .place = {10.0f, 0.0f}, .radii = {5.0f, 5.0f}}};
        Renderer::ImageData meadow{.width = 160, .height = 160};
        for (int pixel = 0; pixel < meadow.width * meadow.height; ++pixel)
            meadow.pixels.append_range(std::array{std::byte{0}, std::byte{0}, std::byte{255}, std::byte{255}});
        level.paintedGround = World::CreatePaintedGround(meadow);

        const World::GroundMap map = CreateGroundMap(level, {});

        EXPECT_FLOAT_EQ(map.Read(glm::vec2(10.0f, 0.0f)).sand, 0.0f);
        EXPECT_FLOAT_EQ(map.Read(glm::vec2(0.0f, 0.0f)).dirt, 0.0f);
    }

    TEST(LevelBuildingTests, LandGoesOnOutsideOfTheBorderAsFarAsTheLevelSays)
    {
        Level level = CreateLevelWithBrook();
        const glm::vec2 usual = CreateGroundMap(level, {}).GetSize();
        level.landMargin = UsualLandMargin + 10;

        const glm::vec2 larger = CreateGroundMap(level, {}).GetSize();

        EXPECT_FLOAT_EQ(larger.x, usual.x + 20.0f);
        EXPECT_FLOAT_EQ(larger.y, usual.y + 20.0f);
    }

    TEST(LevelBuildingTests, FencesThatMeetShareOnePost)
    {
        constexpr FenceRow First{.section = PropKind::RailFence, .sectionCount = 2};
        constexpr float Length = 2.0f * FenceSectionLength;
        const auto countProps = [](const FenceRow& second)
        {
            Level level;
            level.fences = {First, second};

            return CollectProps(level).size();
        };

        // The second one goes on from the end, comes to the same end from the other side, and stands apart.
        EXPECT_EQ(
            countProps(FenceRow{.section = PropKind::RailFence, .x = Length, .headingInDegrees = 40.0f, .sectionCount = 2}),
            5U);
        EXPECT_EQ(countProps(FenceRow{
                      .section = PropKind::RailFence, .x = Length * 2.0f, .headingInDegrees = 180.0f, .sectionCount = 2}),
                  5U);
        EXPECT_EQ(countProps(FenceRow{.section = PropKind::RailFence, .x = Length, .z = 1.0f, .sectionCount = 2}), 6U);
    }

    TEST(LevelBuildingTests, RoadsThatLeaveTheLevelReachTheEdgeOfTheMap)
    {
        Level level = CreateLevelWithBrook();
        level.streams.clear();
        level.roads = {Road{.points = {{0.0f, 0.0f}, {21.0f, 0.0f}}, .hasGrassStrip = false}};

        const World::GroundMap map = CreateGroundMap(level, {});

        EXPECT_GT(map.Read(glm::vec2(map.GetSize().x * 0.5f - 1.0f, 0.0f)).dirt, 0.9f);
        EXPECT_FLOAT_EQ(map.Read(glm::vec2(-10.0f, 0.0f)).dirt, 0.0f); // The other end lies inside
    }

    // Counter-clockwise from above.
    TEST(LevelBuildingTests, PatchesAreTurnedLikeEverythingElse)
    {
        Level level = CreateLevelWithBrook();
        level.streams.clear();
        level.patches = {GroundPatch{.kind = PatchKind::Sand, .radii = {15.0f, 3.0f}, .headingInDegrees = 45.0f}};

        const World::GroundMap map = CreateGroundMap(level, {});

        EXPECT_GT(map.Read(glm::vec2(5.0f, -5.0f)).sand, 0.9f); // To the right and up on the screen
        EXPECT_LT(map.Read(glm::vec2(5.0f, 5.0f)).sand, 0.1f);
    }

    // Uses the levels of the game, one after another.
    class LevelsOfTheGameTests : public testing::TestWithParam<std::string>
    {};

    // So a change in the editor shows only what was really changed.
    TEST_P(LevelsOfTheGameTests, FileIsWrittenAsTheGameWritesIt)
    {
        const std::filesystem::path path = std::filesystem::path(ASSETS_DIRECTORY) / "Levels" / GetParam() / "Level.json";
        const auto level = LoadLevel(path);
        ASSERT_TRUE(level.has_value()) << level.error();
        auto text = Core::ReadTextFile(path);
        ASSERT_TRUE(text.has_value()) << text.error();
        std::erase(*text, '\r'); // Git may have changed the ends of the lines

        EXPECT_EQ(ConvertToJSON(*level), *text);
    }

    INSTANTIATE_TEST_SUITE_P(AllLevels, LevelsOfTheGameTests, testing::Values("TestGround", "TheScouts"),
                             [](const testing::TestParamInfo<std::string>& name) { return name.param; });

    class TestGroundTests : public testing::Test
    {
    protected:
        void SetUp() override
        {
            auto level = LoadLevel(Path);
            ASSERT_TRUE(level.has_value()) << level.error();

            m_level = std::move(*level);
        }

        const std::filesystem::path Path = std::filesystem::path(ASSETS_DIRECTORY) / "Levels" / "TestGround" / "Level.json";
        Level m_level;
    };

    TEST_F(TestGroundTests, PlantsStandInsideAndNotInBlocks)
    {
        const World::LevelSize size = CalculateLevelSize(m_level);
        for (const PlantPlace& plant : m_level.plants)
        {
            const glm::vec2 place(plant.x, plant.z);
            EXPECT_LT(std::abs(plant.x), size.width * 0.5f);
            EXPECT_LT(std::abs(plant.z), size.depth * 0.5f);
            EXPECT_GT(glm::distance(place, m_level.playerPlace), 5.0f);
            for (const Block& block : m_level.blocks)
                EXPECT_GT(CalculateDistance(place, block), 0.5f) << plant.x << ", " << plant.z;
        }
    }

    TEST_F(TestGroundTests, PropsStandInsideAndNotInOtherThings)
    {
        const World::LevelSize size = CalculateLevelSize(m_level);
        for (const PropPlace& prop : CollectProps(m_level))
        {
            const glm::vec2 place(prop.x, prop.z);
            EXPECT_LT(std::abs(prop.x), size.width * 0.5f);
            // The brook goes on behind the border, and so do its low stones.
            if (prop.scale >= MinObstacleScale)
                EXPECT_LT(std::abs(prop.z), size.depth * 0.5f);
            EXPECT_GT(glm::distance(place, m_level.playerPlace), 5.0f);

            const float radius = CalculateReach(prop);
            for (const PlantPlace& plant : m_level.plants)
                EXPECT_GT(glm::distance(place, glm::vec2(plant.x, plant.z)), radius + 0.8f) << prop.x << ", " << prop.z;
            for (const Block& block : m_level.blocks)
                EXPECT_GT(CalculateDistance(place, block), radius) << prop.x << ", " << prop.z;
        }
    }
}
