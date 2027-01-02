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
        const LevelTexts Texts{{"All", "Destroy all"}, {"Camp", "Reach the camp"}, {"Crate", "Find the crate"}};
    }

    TEST(MissionsTests, CountsTheEnemies)
    {
        Battle battle;
        const std::vector<Mission> missions{{.type = MissionType::DestroyTargets, .text = "All"}};
        std::vector<MissionState> states = StartMissions(missions, battle.places, Texts);
        EXPECT_EQ(states[0].title, "Destroy all");
        EXPECT_EQ(states[0].total, 3);

        battle.registry.destroy(battle.enemies[0]);
        UpdateMissions(missions, battle.registry, states);
        EXPECT_EQ(states[0].count, 1);
        EXPECT_EQ(states[0].result, MissionResult::Open);

        battle.registry.destroy(battle.enemies[1]);
        battle.registry.destroy(battle.enemies[2]);
        UpdateMissions(missions, battle.registry, states);
        EXPECT_EQ(states[0].result, MissionResult::Done);
    }

    TEST(MissionsTests, OnlyTheChosenTargetsCount)
    {
        Battle battle;
        battle.places[1].id = 7;
        battle.registry.get<Enemy>(battle.enemies[1]).id = 7;
        const std::vector<Mission> missions{{.type = MissionType::DestroyTargets, .text = "All", .targets = std::vector{7}}};
        std::vector<MissionState> states = StartMissions(missions, battle.places, Texts);
        EXPECT_EQ(states[0].total, 1);

        battle.registry.destroy(battle.enemies[0]);
        UpdateMissions(missions, battle.registry, states);
        EXPECT_EQ(states[0].count, 0);

        battle.registry.destroy(battle.enemies[1]);
        UpdateMissions(missions, battle.registry, states);
        EXPECT_EQ(states[0].result, MissionResult::Done);
    }

    TEST(MissionsTests, MissionThatIsNotFinishedIsLeftOut)
    {
        const Level level{.texts = Texts,
                          .missions = {{},
                                       {.type = MissionType::DestroyTargets},
                                       {.text = "All"},
                                       {.type = MissionType::DestroyTargets, .text = "All", .targets = std::vector<int>()},
                                       {.type = MissionType::ReachPlace, .text = "Nowhere"},
                                       {.type = MissionType::ReachPlace, .text = "Camp"}}};

        const std::vector<Mission> missions = CollectFinishedMissions(level);

        ASSERT_EQ(missions.size(), 1u);
        EXPECT_EQ(missions[0].text, "Camp");
    }

    TEST(MissionsTests, PlaceCountsOnlyAfterTheMissionsBeforeIt)
    {
        Battle battle;
        const std::vector<Mission> missions{
            {.type = MissionType::DestroyTargets, .text = "All"},
            {.type = MissionType::ReachPlace, .text = "Camp", .isHidden = true, .place = Camp}};
        std::vector<MissionState> states = StartMissions(missions, battle.places, Texts);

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
            {.type = MissionType::DestroyTargets, .text = "All"},
            {.type = MissionType::DestroyTargets, .text = "All", .isAdditional = true},
            {.type = MissionType::ReachPlace, .text = "Crate", .isAdditional = true, .place = Camp}};
        std::vector<MissionState> states = StartMissions(missions, battle.places, Texts);

        battle.DrivePlayer(Camp.x, Camp.y);
        UpdateMissions(missions, battle.registry, states);
        EXPECT_EQ(states[0].result, MissionResult::Open);
        EXPECT_EQ(states[2].result, MissionResult::Done);
    }
}
