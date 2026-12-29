#include "Gameplay/HeavyScene.h"
#include "Gameplay/TankDriving.h"
#include "Gameplay/TankTurret.h"
#include "World/Components.h"

#include <glm/geometric.hpp>
#include <glm/vec2.hpp>
#include <gtest/gtest.h>

#include <cstddef>

namespace SmallCaliber::Gameplay
{
    TEST(HeavySceneTests, HasHundredsOfThingsInsideOfTheLevel)
    {
        const std::vector<Block> blocks = CreateHeavySceneBlocks();
        const std::vector<StartPlace> tanks = CreateHeavySceneTanks();

        EXPECT_EQ(blocks.size(), 300);
        EXPECT_EQ(tanks.size(), 30);
        for (const Block& block : blocks)
        {
            EXPECT_LT(std::abs(block.x), 58.0f);
            EXPECT_LT(std::abs(block.z), 30.0f);
        }
    }

    TEST(HeavySceneTests, KeepsOnlyTheGroundOfTheLevel)
    {
        Level level{.title = "Test"};
        level.roads.resize(1);
        level.streams.resize(1);
        level.plants.resize(1);
        level.props.resize(1);
        level.fences.resize(1);

        const Level scene = CreateHeavyScene(level);

        EXPECT_EQ(scene.roads.size(), 1);
        EXPECT_TRUE(scene.streams.empty() && scene.plants.empty() && scene.props.empty() && scene.fences.empty());
        EXPECT_EQ(scene.blocks.size(), 300);
    }

    // Otherwise two measurements could not be compared.
    TEST(HeavySceneTests, IsTheSameEveryTime)
    {
        const std::vector<Block> first = CreateHeavySceneBlocks();
        const std::vector<Block> second = CreateHeavySceneBlocks();

        ASSERT_EQ(first.size(), second.size());
        for (std::size_t index = 0; index < first.size(); ++index)
        {
            EXPECT_EQ(first[index].x, second[index].x);
            EXPECT_EQ(first[index].z, second[index].z);
        }
    }

    TEST(HeavySceneTests, TanksHaveRoomForTheirCircles)
    {
        const std::vector<StartPlace> tanks = CreateHeavySceneTanks();
        for (std::size_t first = 0; first < tanks.size(); ++first)
        {
            EXPECT_GT(glm::length(tanks[first].position), 9.0f); // The player starts in the middle
            for (std::size_t second = first + 1; second < tanks.size(); ++second)
                EXPECT_GE(glm::distance(tanks[first].position, tanks[second].position), 9.0f);
        }
    }

    TEST(HeavySceneTests, TanksNeverStopTurning)
    {
        entt::registry registry;
        const entt::entity tank = registry.create();
        registry.emplace<World::Placement>(tank);
        registry.emplace<TankDrive>(tank);
        registry.emplace<TankTurret>(tank);
        registry.emplace<CirclingTank>(tank);

        SteerCirclingTanks(registry, 0.0);
        const glm::vec2 firstDirection = registry.get<TankDrive>(tank).moveDirection;
        SteerCirclingTanks(registry, 0.5);
        const glm::vec2 secondDirection = registry.get<TankDrive>(tank).moveDirection;

        EXPECT_GT(glm::length(firstDirection), 0.1f);
        EXPECT_NEAR(glm::length(firstDirection), glm::length(secondDirection), 0.001f);
        EXPECT_GT(glm::distance(firstDirection, secondDirection), 0.1f);
        EXPECT_TRUE(registry.get<TankTurret>(tank).aimPoint.has_value());
    }
}
