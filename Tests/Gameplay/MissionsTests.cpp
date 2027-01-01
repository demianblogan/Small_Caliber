#include "Gameplay/Enemy.h"
#include "Gameplay/Missions.h"
#include "Gameplay/Player.h"
#include "World/Components.h"

#include <entt/entity/registry.hpp>
#include <glm/vec3.hpp>
#include <gtest/gtest.h>

#include <vector>

namespace SmallCaliber::Gameplay
{
    namespace
    {
        // Two Scouts and a Grunt, far away from the player.
        struct Battle
        {
            Battle()
            {
                registry.emplace<Player>(player);
                registry.emplace<World::Placement>(player);
                for (const EnemyPlace& place : places)
                    enemies.push_back(CreateEnemy(place.kind));
            }

            entt::entity CreateEnemy(EnemyKind kind)
            {
                const entt::entity enemy = registry.create();
                registry.emplace<Enemy>(enemy, Enemy{.kind = kind});

                return enemy;
            }

            void DrivePlayer(float x, float z)
            {
                registry.get<World::Placement>(player).position = glm::vec3(x, 0.0f, z);
            }

            std::vector<EnemyPlace> places{{.kind = EnemyKind::Scout}, {.kind = EnemyKind::Grunt}, {.kind = EnemyKind::Scout}};
            entt::registry registry;
            entt::entity player = registry.create();
            std::vector<entt::entity> enemies;
        };

        constexpr glm::vec2 Camp(0.0f, -50.0f);
    }

    TEST(MissionsTests, CountsOnlyTheEnemiesThatAreMeant)
    {
        Battle battle;
        const std::vector<Mission> missions{{.title = "Scouts", .enemy = EnemyKind::Scout}, {.title = "All"}};
        std::vector<MissionState> states = StartMissions(missions, battle.places);
        EXPECT_EQ(states[0].total, 2);
        EXPECT_EQ(states[1].total, 3);

        battle.registry.destroy(battle.enemies[0]);
        UpdateMissions(missions, battle.registry, states);
        EXPECT_EQ(states[0].count, 1);
        EXPECT_EQ(states[0].result, MissionResult::Open);

        battle.registry.destroy(battle.enemies[2]);
        UpdateMissions(missions, battle.registry, states);
        EXPECT_EQ(states[0].result, MissionResult::Done);
        EXPECT_EQ(states[1].count, 2);
        EXPECT_EQ(states[1].result, MissionResult::Open);
    }

    TEST(MissionsTests, PlaceCountsOnlyAfterTheMissionsBeforeIt)
    {
        Battle battle;
        const std::vector<Mission> missions{
            {.title = "All"}, {.kind = MissionKind::ReachPlace, .title = "Camp", .isHidden = true, .place = Camp}};
        std::vector<MissionState> states = StartMissions(missions, battle.places);

        battle.DrivePlayer(Camp.x + 2.0f, Camp.y);
        UpdateMissions(missions, battle.registry, states);
        EXPECT_TRUE(states[1].isHidden);
        EXPECT_FALSE(states[1].isReachable);
        EXPECT_EQ(states[1].result, MissionResult::Open);

        battle.DrivePlayer(0.0f, 0.0f);
        for (const entt::entity enemy : battle.enemies)
            battle.registry.destroy(enemy);
        UpdateMissions(missions, battle.registry, states);
        EXPECT_FALSE(states[1].isHidden);
        EXPECT_TRUE(states[1].isReachable);
        EXPECT_EQ(states[1].result, MissionResult::Open);

        battle.DrivePlayer(Camp.x + 2.0f, Camp.y);
        UpdateMissions(missions, battle.registry, states);
        EXPECT_EQ(states[1].result, MissionResult::Done);

        battle.DrivePlayer(0.0f, 0.0f);
        UpdateMissions(missions, battle.registry, states);
        EXPECT_EQ(states[1].result, MissionResult::Done);
    }

    TEST(MissionsTests, AdditionalPlaceDoesNotWait)
    {
        Battle battle;
        const std::vector<Mission> missions{
            {.title = "All"},
            {.title = "Scouts", .isAdditional = true, .enemy = EnemyKind::Scout},
            {.kind = MissionKind::ReachPlace, .title = "Crate", .isAdditional = true, .place = Camp}};
        std::vector<MissionState> states = StartMissions(missions, battle.places);

        battle.DrivePlayer(Camp.x, Camp.y);
        UpdateMissions(missions, battle.registry, states);
        EXPECT_EQ(states[0].result, MissionResult::Open);
        EXPECT_EQ(states[2].result, MissionResult::Done);
    }
}
