#include "Gameplay/DrivingMap.h"
#include "Gameplay/Enemy.h"
#include "Gameplay/EnemyChase.h"
#include "Gameplay/EnemyGunnery.h"
#include "Gameplay/EnemyOrders.h"
#include "Gameplay/EnemyPost.h"
#include "Gameplay/EnemySenses.h"
#include "Gameplay/Player.h"
#include "Gameplay/TankDriving.h"
#include "Gameplay/TankTurret.h"
#include "Gameplay/WayDriving.h"
#include "Physics/PhysicsWorld.h"
#include "World/Components.h"

#include <glm/geometric.hpp>
#include <glm/trigonometric.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <gtest/gtest.h>

#include <algorithm>
#include <vector>

namespace SmallCaliber::Gameplay
{
    // Enemies and a player that only stands, on an open level of 120 x 120 m around the origin.
    class EnemyChaseTests : public testing::Test
    {
    protected:
        static constexpr float TickSeconds = 1.0f / 60.0f;

        EnemyChaseTests()
        {
            m_player = AddTank(glm::vec2(0.0f, -15.0f));
            m_registry.emplace<Player>(m_player);
        }

        entt::entity AddTank(glm::vec2 place)
        {
            const glm::vec3 position(place.x, 0.0f, place.y);
            const entt::entity tank = m_registry.create();
            m_registry.emplace<World::Placement>(tank, World::Placement{.position = position});
            m_registry.emplace<TankDrive>(
                tank,
                TankDrive{.handling = {.maxSpeed = 6.0f, .reverseSpeed = 4.0f, .acceleration = 10.0f, .braking = 18.0f}});
            m_registry.emplace<TankTurret>(tank);
            m_registry.emplace<Physics::BodyHandle>(
                tank, m_physics.AddMovingBox(Physics::Box{.position = position, .size = {2.42f, 4.21f}}));

            return tank;
        }

        entt::entity AddEnemy(const EnemyPlace& enemy)
        {
            const entt::entity tank = AddTank(enemy.place);
            m_registry.emplace<Enemy>(tank);
            m_registry.emplace<EnemySenses>(tank).ranges = EnemyRanges{.sightRadius = 18.0f, .pursuitRadius = 30.0f};
            m_registry.emplace<EnemyPost>(tank, EnemyPost{.line = CollectPost(enemy),
                                                          .isPursuitEndless = enemy.isPursuitEndless,
                                                          .isHolding = enemy.order == EnemyOrder::Hold});
            if (NeedsRoute(enemy.order))
                m_registry.emplace<RouteDriving>(tank, CreateRouteDriving(enemy));

            return tank;
        }

        void PutPlayer(glm::vec2 place)
        {
            m_registry.get<World::Placement>(m_player).position = glm::vec3(place.x, 0.0f, place.y);
            m_physics.SetPlace(m_registry.get<Physics::BodyHandle>(m_player), glm::vec3(place.x, 0.0f, place.y), 0.0f);
        }

        void Run(float seconds)
        {
            for (float time = 0.0f; time < seconds; time += TickSeconds)
            {
                ChasePlayers(m_registry, m_physics, m_map, TickSeconds);
                FollowRoutes(m_registry, TickSeconds);
                SteerAlongWays(m_registry, m_map, {}, TickSeconds);
                DriveTanks(m_registry, m_physics, TickSeconds);
                m_physics.Step(TickSeconds);
                MoveTanks(m_registry, m_physics, TickSeconds);
                NoticePlayers(m_registry, m_physics, TickSeconds);
                TurnTurrets(m_registry, TickSeconds);
            }
        }

        [[nodiscard]] glm::vec2 GetPlace(entt::entity tank) const
        {
            const glm::vec3 position = m_registry.get<World::Placement>(tank).position;

            return glm::vec2(position.x, position.z);
        }

        [[nodiscard]] float GetDistance(entt::entity tank) const
        {
            return glm::distance(GetPlace(tank), GetPlace(m_player));
        }

        entt::registry m_registry;
        Physics::PhysicsWorld m_physics;
        DrivingMap m_map{std::vector<glm::vec2>{{-60.0f, -60.0f}, {60.0f, -60.0f}, {60.0f, 60.0f}, {-60.0f, 60.0f}}, {}};
        entt::entity m_player = entt::null;
    };

    TEST_F(EnemyChaseTests, WhoHoldsItsPlaceNeverLeavesIt)
    {
        const entt::entity enemy = AddEnemy(EnemyPlace{.order = EnemyOrder::Hold});
        Run(3.0f);
        EXPECT_TRUE(m_registry.get<EnemySenses>(enemy).isPlayerNoticed);
        PutPlayer({0.0f, -5.0f}); // The others would back off
        Run(2.0f);
        PutPlayer({0.0f, -40.0f}); // Gone
        Run(8.0f);

        EXPECT_LT(glm::length(GetPlace(enemy)), 0.01f);
    }

    TEST_F(EnemyChaseTests, EnemyComesNearAndStops)
    {
        const entt::entity enemy = AddEnemy(EnemyPlace{});
        Run(5.0f);

        EXPECT_GT(GetDistance(enemy), 8.0f);
        EXPECT_LT(GetDistance(enemy), 10.5f);
        EXPECT_FLOAT_EQ(m_registry.get<TankDrive>(enemy).speed, 0.0f);

        PutPlayer({5.0f, -20.0f});
        Run(4.0f);
        EXPECT_LT(GetDistance(enemy), 10.5f);
    }

    TEST_F(EnemyChaseTests, EnemyBacksOffFromAPlayerThatIsTooNear)
    {
        PutPlayer({0.0f, -5.2f});
        const entt::entity enemy = AddEnemy(EnemyPlace{});
        Run(3.0f);

        EXPECT_GT(GetDistance(enemy), 7.5f);
        EXPECT_LT(GetDistance(enemy), 10.0f);
    }

    TEST_F(EnemyChaseTests, NobodyLeavesThePursuitRadius)
    {
        const entt::entity enemy = AddEnemy(EnemyPlace{});
        const entt::entity endless = AddEnemy(EnemyPlace{.place = {12.0f, 0.0f}, .isPursuitEndless = true});
        float farthest = 0.0f;
        for (float z = -15.0f; z > -55.0f; z -= 1.0f)
        {
            PutPlayer({6.0f, z});
            Run(0.25f);
            farthest = std::max(farthest, glm::length(GetPlace(enemy)));
        }
        Run(2.0f);
        farthest = std::max(farthest, glm::length(GetPlace(enemy)));

        EXPECT_GT(farthest, 25.0f);
        EXPECT_LT(farthest, 30.5f);
        EXPECT_GT(glm::distance(GetPlace(endless), glm::vec2(12.0f, 0.0f)), 32.0f);
    }

    TEST_F(EnemyChaseTests, EnemyLooksAroundTheCornerAfterAPlayerThatHides)
    {
        const entt::entity enemy = AddEnemy(EnemyPlace{});
        Run(0.1f);

        const glm::vec2 middle(0.0f, -10.0f);
        const glm::vec2 size(8.0f, 2.0f);
        m_map.Add(Hindrance::Closed, FootprintPart{.middle = middle, .size = size});
        m_physics.AddObstacle(Physics::Box{.position = glm::vec3(middle.x, 0.0f, middle.y), .size = size});
        Run(6.0f);

        EXPECT_TRUE(m_registry.get<EnemySenses>(enemy).isPlayerNoticed);
        EXPECT_TRUE(IsFireLineFree(m_registry, m_physics, enemy, GetPlace(enemy), GetPlace(m_player)));
    }

    TEST_F(EnemyChaseTests, EnemyGoesAsideIfAFriendIsInTheWay)
    {
        const entt::entity front = AddEnemy(EnemyPlace{.place = {0.0f, -6.0f}});
        const entt::entity rear = AddEnemy(EnemyPlace{.place = {0.0f, 0.0f}});
        ASSERT_FALSE(IsFireLineFree(m_registry, m_physics, rear, GetPlace(rear), GetPlace(m_player)));
        Run(8.0f);

        EXPECT_TRUE(IsFireLineFree(m_registry, m_physics, rear, GetPlace(rear), GetPlace(m_player)));
        EXPECT_LT(GetDistance(rear), 13.5f);
        EXPECT_LT(glm::distance(GetPlace(front), glm::vec2(0.0f, -6.0f)), 1.0f);
    }

    TEST_F(EnemyChaseTests, WhoLosesThePlayerSearchesAndGoesBack)
    {
        const entt::entity standing = AddEnemy(EnemyPlace{.place = {-10.0f, 0.0f}});
        const entt::entity patrol =
            AddEnemy(EnemyPlace{.place = {10.0f, 0.0f}, .order = EnemyOrder::Patrol, .route = {{10.0f, 20.0f}}});
        m_registry.get<EnemyPost>(standing).heading = glm::radians(40.0f);
        PutPlayer({-8.0f, -16.0f});
        Run(4.0f);
        ASSERT_TRUE(m_registry.all_of<Chasing>(standing));

        // To the place where the player was seen last, with the turret turning there.
        PutPlayer({50.0f, 50.0f});
        Run(4.0f);
        EXPECT_TRUE(m_registry.get<EnemySenses>(standing).isSearching);
        EXPECT_LT(glm::distance(GetPlace(standing), glm::vec2(-8.0f, -16.0f)), 2.5f);

        Run(12.0f);
        EXPECT_FALSE(m_registry.all_of<Chasing>(standing));
        EXPECT_FALSE(m_registry.all_of<TurningBack>(standing));
        EXPECT_LT(glm::distance(GetPlace(standing), glm::vec2(-10.0f, 0.0f)), 1.0f);
        EXPECT_NEAR(m_registry.get<World::Placement>(standing).heading, glm::radians(40.0f), 0.05f);

        const glm::vec2 before = GetPlace(patrol);
        Run(2.0f);
        EXPECT_GT(glm::distance(GetPlace(patrol), before), 1.0f);
    }

    TEST_F(EnemyChaseTests, EnemiesGoBackWhenThePlayerIsDestroyed)
    {
        const entt::entity enemy = AddEnemy(EnemyPlace{});
        Run(3.0f);
        const glm::vec2 end = GetPlace(m_player);
        const float distance = glm::distance(GetPlace(enemy), end);
        ASSERT_GT(glm::length(GetPlace(enemy)), 2.0f);

        m_registry.remove<Player>(m_player);
        ForgetPlayers(m_registry);
        Run(1.5f);
        EXPECT_FALSE(m_registry.all_of<Chasing>(enemy));
        EXPECT_GT(glm::distance(GetPlace(enemy), end), distance);

        Run(5.0f);
        EXPECT_LT(glm::length(GetPlace(enemy)), 1.5f);
    }

    TEST_F(EnemyChaseTests, TankThatStandsLooksAfterANoiseNearItsPost)
    {
        PutPlayer({50.0f, 50.0f});
        const entt::entity standing = AddEnemy(EnemyPlace{});
        const entt::entity patrol =
            AddEnemy(EnemyPlace{.place = {12.0f, 0.0f}, .order = EnemyOrder::Patrol, .route = {{12.0f, 20.0f}}});
        HearShot(m_registry, glm::vec3(0.0f, 0.0f, -24.0f));
        float farthest = 0.0f;
        for (int second = 0; second < 7; ++second)
        {
            Run(1.0f);
            farthest = std::max(farthest, glm::length(GetPlace(standing)));
        }

        EXPECT_GT(farthest, 12.5f);
        EXPECT_LT(farthest, 15.5f);
        EXPECT_TRUE(m_registry.get<EnemySenses>(standing).isSearching);
        EXPECT_FALSE(m_registry.all_of<Chasing>(patrol));
        EXPECT_GT(GetPlace(patrol).y, 2.0f);

        Run(10.0f);
        EXPECT_LT(glm::length(GetPlace(standing)), 1.0f);
    }

    TEST_F(EnemyChaseTests, WhoIsHitComesAlsoFromFartherAway)
    {
        PutPlayer({0.0f, -28.0f});
        const entt::entity enemy = AddEnemy(EnemyPlace{});
        FeelHit(m_registry, ShellHit{.body = m_registry.get<Physics::BodyHandle>(enemy),
                                     .shooter = m_registry.get<Physics::BodyHandle>(m_player)});
        Run(5.0f);

        EXPECT_TRUE(m_registry.get<EnemySenses>(enemy).isPlayerNoticed);
        EXPECT_LT(GetDistance(enemy), 10.5f);
    }

    TEST_F(EnemyChaseTests, NobodySearchesForeverIfThePlaceCannotBeReached)
    {
        PutPlayer({50.0f, 50.0f});
        m_map.Add(Hindrance::Closed, FootprintPart{.middle = {0.0f, -10.0f}, .size = {120.0f, 4.0f}});
        const entt::entity enemy = AddEnemy(EnemyPlace{});
        HearShot(m_registry, glm::vec3(0.0f, 0.0f, -14.0f));
        Run(20.0f);

        EXPECT_FALSE(m_registry.all_of<Chasing>(enemy));
        EXPECT_LT(glm::length(GetPlace(enemy)), 1.0f);
    }
}
