#include "Gameplay/Groves.h"
#include "Gameplay/LevelBuilding.h"

#include <glm/geometric.hpp>
#include <glm/vec2.hpp>
#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <vector>

namespace SmallCaliber::Gameplay
{
    namespace
    {
        // A square of 80 x 80 m with the player in a corner and a grove in the middle.
        Level CreateLevelWithGrove(GroveKind kind)
        {
            Level level;
            level.border = {BorderCorner{{-40.0f, -40.0f}}, BorderCorner{{40.0f, -40.0f}}, BorderCorner{{40.0f, 40.0f}},
                            BorderCorner{{-40.0f, 40.0f}}};
            level.playerPlace = glm::vec2(-35.0f, 35.0f);
            level.groves = {Grove{.kind = kind, .radii = {15.0f, 10.0f}}};

            return level;
        }

        GroveContents Grow(const Level& level)
        {
            const std::vector<PropPlace> props = CollectProps(level);

            return GrowGroves(level, props, CreateGroundMap(level, props));
        }

        bool AreEqual(const PlantPlace& a, const PlantPlace& b)
        {
            return a.kind == b.kind && a.x == b.x && a.z == b.z && a.headingInDegrees == b.headingInDegrees &&
                   a.scale == b.scale;
        }
    }

    TEST(GrovesTests, PlantsFillTheEllipseAndKeepTheirDistance)
    {
        const std::vector<PlantPlace> plants = Grow(CreateLevelWithGrove(GroveKind::BirchGrove)).plants;

        EXPECT_GT(plants.size(), 25u);
        for (std::size_t index = 0; index < plants.size(); ++index)
        {
            const glm::vec2 place(plants[index].x, plants[index].z);
            EXPECT_LE(glm::length(place / glm::vec2(15.0f, 10.0f)), 1.001f);
            for (std::size_t other = index + 1; other < plants.size(); ++other)
                EXPECT_GT(glm::distance(place, glm::vec2(plants[other].x, plants[other].z)), 1.5f);
        }
        EXPECT_GT(std::ranges::count(plants, PlantKind::Birch, &PlantPlace::kind), std::ssize(plants) / 2);
    }

    TEST(GrovesTests, RocksAreProps)
    {
        const GroveContents contents = Grow(CreateLevelWithGrove(GroveKind::Rocks));

        EXPECT_TRUE(contents.plants.empty());
        EXPECT_GT(contents.props.size(), 10u);
    }

    TEST(GrovesTests, DensityAndSeedChangeTheGrove)
    {
        Level level = CreateLevelWithGrove(GroveKind::OldForest);
        const std::vector<PlantPlace> usual = Grow(level).plants;
        const std::vector<PlantPlace> again = Grow(level).plants;
        EXPECT_TRUE(std::ranges::equal(usual, again, AreEqual));

        level.groves.front().seed = 2;
        EXPECT_FALSE(std::ranges::equal(usual, Grow(level).plants, AreEqual));

        level.groves.front().densityInPercent = 40;
        const std::size_t thin = Grow(level).plants.size();
        level.groves.front().densityInPercent = 180;
        const std::size_t dense = Grow(level).plants.size();
        EXPECT_LT(thin * 2, usual.size() + 5);
        EXPECT_GT(dense, usual.size() + usual.size() / 3);
    }

    TEST(GrovesTests, IsTurnedCounterClockwise)
    {
        Level level = CreateLevelWithGrove(GroveKind::Bushes);
        level.groves.front().radii = glm::vec2(20.0f, 3.0f);
        level.groves.front().headingInDegrees = 45.0f;

        // Along the way to the right and up on the screen.
        for (const PlantPlace& plant : Grow(level).plants)
            EXPECT_LT(std::abs(plant.x + plant.z), 4.5f);
    }

    TEST(GrovesTests, RoadsWaterAndTheTapeStayFree)
    {
        Level level = CreateLevelWithGrove(GroveKind::FirForest);
        level.groves.front().radii = glm::vec2(45.0f);
        level.roads = {Road{.points = {{0.0f, -50.0f}, {0.0f, 50.0f}}}};
        level.streams = {Stream{.points = {{-50.0f, 0.0f}, {50.0f, 0.0f}}}};

        const std::vector<PlantPlace> plants = Grow(level).plants;

        EXPECT_GT(plants.size(), 100u);
        for (const PlantPlace& plant : plants)
        {
            EXPECT_GT(std::abs(plant.x), 2.8f);
            EXPECT_GT(std::abs(plant.z), 2.3f);
            EXPECT_GT(std::abs(40.0f - std::abs(plant.x)), 2.0f);
            EXPECT_GT(std::abs(40.0f - std::abs(plant.z)), 2.0f);
            EXPECT_GT(glm::distance(glm::vec2(plant.x, plant.z), level.playerPlace), 6.0f);
        }
    }

    TEST(GrovesTests, SideWithoutTapeMayBeOvergrown)
    {
        Level level = CreateLevelWithGrove(GroveKind::OldForest);
        level.border[0].hasTape = false; // The upper side
        level.groves.front().place = glm::vec2(0.0f, -40.0f);

        EXPECT_TRUE(
            std::ranges::any_of(Grow(level).plants, [](const PlantPlace& plant) { return std::abs(plant.z + 40.0f) < 1.0f; }));
    }

    TEST(GrovesTests, ThingsOfTheDesignerOnlyTakeTheirOwnPlace)
    {
        Level level = CreateLevelWithGrove(GroveKind::OldForest);
        const std::vector<PlantPlace> before = Grow(level).plants;
        level.props = {PropPlace{.kind = PropKind::ArmyTent}};
        level.plants = {PlantPlace{.kind = PlantKind::Oak, .x = 8.0f}};
        level.blocks = {Block{.x = -8.0f, .size = {1.0f, 1.0f, 8.0f}}};

        const std::vector<PlantPlace> after = Grow(level).plants;

        EXPECT_LT(after.size(), before.size());
        for (const PlantPlace& plant : after)
        {
            EXPECT_TRUE(std::ranges::any_of(before, [&plant](const PlantPlace& other) { return AreEqual(plant, other); }));
            EXPECT_GT(glm::length(glm::vec2(plant.x, plant.z)), 3.0f);
            EXPECT_GT(glm::distance(glm::vec2(plant.x, plant.z), glm::vec2(8.0f, 0.0f)), 2.8f);
            EXPECT_FALSE(std::abs(plant.x + 8.0f) < 1.0f && std::abs(plant.z) < 4.0f);
        }
    }

    TEST(GrovesTests, GrovesMayOverlap)
    {
        Level level = CreateLevelWithGrove(GroveKind::OldForest);
        level.groves.push_back(Grove{.kind = GroveKind::BirchGrove, .place = {8.0f, 0.0f}, .radii = {15.0f, 10.0f}});

        const std::vector<PlantPlace> plants = Grow(level).plants;

        for (std::size_t first = 0; first < plants.size(); ++first)
            for (std::size_t second = first + 1; second < plants.size(); ++second)
                EXPECT_GT(
                    glm::distance(glm::vec2(plants[first].x, plants[first].z), glm::vec2(plants[second].x, plants[second].z)),
                    1.5f);
    }
}
