#include "Gameplay/BattleScene.h"

#include <glm/geometric.hpp>
#include <glm/vec2.hpp>
#include <gtest/gtest.h>

#include <algorithm>

namespace SmallCaliber::Gameplay
{
    TEST(BattleSceneTests, ManyEnemiesSurroundThePlayer)
    {
        const Level battle = CreateBattle(Level{.playerPlace = glm::vec2(5.0f, 40.0f), .missions = {Mission{}}});

        EXPECT_EQ(battle.enemies.size(), 18);
        EXPECT_TRUE(battle.missions.empty());
        for (const EnemyPlace& enemy : battle.enemies)
        {
            const float distance = glm::distance(enemy.place, battle.playerPlace);
            EXPECT_GT(distance, 6.0f);
            EXPECT_LT(distance, 23.0f);
        }
        const auto isAt = [&](float x, float z)
        {
            return std::ranges::any_of(battle.enemies,
                                       [&](const EnemyPlace& enemy) { return enemy.place == glm::vec2(x, z); });
        };
        EXPECT_TRUE(isAt(-1.5f, 40.0f) && isAt(11.5f, 40.0f)); // At both sides
    }

    TEST(BattleSceneTests, OnlyThingsInTheWayAreRemoved)
    {
        Level level{.playerPlace = glm::vec2(5.0f, 40.0f)};
        level.plants = {PlantPlace{.x = 8.0f, .z = 40.0f}, PlantPlace{.x = 5.0f, .z = -40.0f}};
        level.props = {PropPlace{.x = 8.0f, .z = 40.0f}, PropPlace{.x = 5.0f, .z = -40.0f}};
        level.roads.resize(1);

        const Level battle = CreateBattle(level);

        ASSERT_EQ(battle.plants.size(), 1);
        EXPECT_EQ(battle.plants.front().z, -40.0f);
        EXPECT_EQ(battle.props.size(), 1);
        EXPECT_EQ(battle.roads.size(), 1);
    }
}
