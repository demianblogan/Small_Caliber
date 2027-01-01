#include "Gameplay/Enemy.h"
#include "Gameplay/EnemySenses.h"
#include "Gameplay/Player.h"
#include "Gameplay/TankDriving.h"
#include "Gameplay/TankTurret.h"
#include "World/Components.h"

#include <glm/trigonometric.hpp>
#include <glm/vec2.hpp>
#include <gtest/gtest.h>

namespace SmallCaliber::Gameplay
{
    namespace
    {
        constexpr float Tick = 1.0f / 60.0f; // In seconds
    }

    // The enemy stands in the middle and looks to -Z.
    class EnemySensesTests : public testing::Test
    {
    protected:
        EnemySensesTests()
        {
            m_registry.emplace<World::Placement>(m_enemy);
            m_registry.emplace<TankDrive>(m_enemy);
            m_registry.emplace<TankTurret>(m_enemy);
            m_registry.emplace<LookingAround>(m_enemy);
            m_registry.emplace<EnemySenses>(m_enemy).ranges = EnemyRanges{
                .sightRadius = 18.0f, .sightAngle = glm::radians(100.0f), .engineRadius = 6.0f, .shotRadius = 25.0f};
            m_registry.emplace<Player>(m_player);
            m_registry.emplace<World::Placement>(m_player);
        }

        bool IsNoticedAt(float x, float z)
        {
            m_registry.get<World::Placement>(m_player).position = glm::vec3(x, 0.0f, z);
            NoticePlayers(m_registry, m_physics, Tick);

            return GetSenses().isPlayerNoticed;
        }

        [[nodiscard]] const EnemySenses& GetSenses() const
        {
            return m_registry.get<EnemySenses>(m_enemy);
        }

        entt::registry m_registry;
        Physics::PhysicsWorld m_physics;
        const entt::entity m_enemy = m_registry.create();
        const entt::entity m_player = m_registry.create();
    };

    TEST_F(EnemySensesTests, CrewSeesFarToTheFrontAndHearsNearAllAround)
    {
        EXPECT_FALSE(IsNoticedAt(0.0f, -18.5f));
        EXPECT_FALSE(IsNoticedAt(0.0f, 6.5f));   // Behind
        EXPECT_FALSE(IsNoticedAt(10.0f, -7.0f)); // 55 degrees to the side
        EXPECT_FALSE(GetSenses().suspiciousPlace.has_value());

        EXPECT_TRUE(IsNoticedAt(10.0f, -9.0f)); // 48 degrees to the side
        EXPECT_TRUE(IsNoticedAt(0.0f, -17.5f));
        EXPECT_FALSE(IsNoticedAt(0.0f, 30.0f));
        EXPECT_TRUE(IsNoticedAt(0.0f, 5.5f));
    }

    TEST_F(EnemySensesTests, SightFollowsTheTurret)
    {
        m_registry.get<TankTurret>(m_enemy).heading = glm::radians(180.0f);

        EXPECT_FALSE(IsNoticedAt(0.0f, -10.0f));
        EXPECT_TRUE(IsNoticedAt(0.0f, 10.0f));
    }

    TEST_F(EnemySensesTests, OnlyWideHighThingsHideATank)
    {
        m_physics.AddRoundObstacle(glm::vec3(0.0f, 0.0f, -6.0f), 0.4f); // A trunk
        m_physics.AddObstacle(Physics::Box{.position = glm::vec3(0.0f, 0.0f, -7.0f), .size = glm::vec2(9.0f, 1.0f)},
                              Physics::ObstacleHeight::Low);
        m_physics.AddTarget(Physics::Box{.position = glm::vec3(0.0f, 0.0f, -8.0f), .size = glm::vec2(9.0f, 0.2f)}); // A fence
        EXPECT_TRUE(IsNoticedAt(0.0f, -12.0f));

        m_physics.AddObstacle(Physics::Box{.position = glm::vec3(0.0f, 0.0f, -9.0f), .size = glm::vec2(9.0f, 1.0f)});
        EXPECT_FALSE(IsNoticedAt(0.0f, -12.0f));
    }

    TEST_F(EnemySensesTests, NoticedPlayerIsLostALittleFartherAway)
    {
        EXPECT_FALSE(IsNoticedAt(0.0f, -19.0f));
        EXPECT_TRUE(IsNoticedAt(0.0f, -17.0f));
        EXPECT_TRUE(IsNoticedAt(0.0f, -19.0f));
        EXPECT_FALSE(IsNoticedAt(0.0f, -20.0f));
    }

    TEST_F(EnemySensesTests, TurretFollowsThePlayerAndThenLooksAroundAgain)
    {
        ASSERT_TRUE(IsNoticedAt(3.0f, -10.0f));
        EXPECT_EQ(m_registry.get<TankTurret>(m_enemy).aimPoint, glm::vec3(3.0f, 0.0f, -10.0f));

        // Lost: the crew still looks there for a while.
        ASSERT_FALSE(IsNoticedAt(0.0f, 40.0f));
        EXPECT_EQ(GetSenses().suspiciousPlace, glm::vec3(3.0f, 0.0f, -10.0f));

        Core::RandomGenerator random;
        for (int tick = 0; tick < 5 * 60; ++tick)
        {
            LookAround(m_registry, Tick, random);
            NoticePlayers(m_registry, m_physics, Tick);
        }
        EXPECT_FALSE(GetSenses().suspiciousPlace.has_value());
        EXPECT_NE(m_registry.get<TankTurret>(m_enemy).aimPoint, glm::vec3(3.0f, 0.0f, -10.0f));
    }

    TEST_F(EnemySensesTests, ShotIsHeardFartherThanTheEngine)
    {
        ASSERT_FALSE(IsNoticedAt(0.0f, 40.0f));

        HearShot(m_registry, glm::vec3(0.0f, 0.0f, 26.0f));
        EXPECT_FALSE(GetSenses().suspiciousPlace.has_value());

        const glm::vec3 place(0.0f, 0.0f, 24.0f);
        HearShot(m_registry, place);
        NoticePlayers(m_registry, m_physics, Tick);
        EXPECT_EQ(GetSenses().suspiciousPlace, place);
        EXPECT_EQ(m_registry.get<TankTurret>(m_enemy).aimPoint, place);
        EXPECT_FALSE(GetSenses().isPlayerNoticed);
    }

    TEST_F(EnemySensesTests, ExplosionIsHeardIfTheShotWasTooFarAway)
    {
        const Physics::BodyHandle playerBody{2};
        m_registry.emplace<Physics::BodyHandle>(m_player, playerBody);
        const ShellHit near{.position = glm::vec3(3.0f, 1.5f, 20.0f), .shooter = playerBody};

        // The shot itself was heard.
        ASSERT_FALSE(IsNoticedAt(0.0f, 24.0f));
        HearExplosion(m_registry, near);
        EXPECT_FALSE(GetSenses().suspiciousPlace.has_value());

        ASSERT_FALSE(IsNoticedAt(0.0f, 40.0f));
        HearExplosion(m_registry, ShellHit{.position = glm::vec3(0.0f, 0.0f, 26.0f), .shooter = playerBody});
        HearExplosion(m_registry, ShellHit{.position = near.position, .shooter = Physics::BodyHandle{3}});
        EXPECT_FALSE(GetSenses().suspiciousPlace.has_value());

        HearExplosion(m_registry, near);
        EXPECT_EQ(GetSenses().suspiciousPlace, glm::vec3(3.0f, 0.0f, 20.0f));
        EXPECT_FALSE(GetSenses().isPlayerKnown);
    }

    TEST_F(EnemySensesTests, WhoIsHitByAPlayerKnowsWhereItIs)
    {
        const Physics::BodyHandle enemyBody{1};
        const Physics::BodyHandle playerBody{2};
        const Physics::BodyHandle otherBody{3};
        m_registry.emplace<Physics::BodyHandle>(m_enemy, enemyBody);
        m_registry.emplace<Physics::BodyHandle>(m_player, playerBody);
        ASSERT_FALSE(IsNoticedAt(0.0f, 50.0f));

        FeelHit(m_registry, ShellHit{.body = otherBody, .shooter = playerBody});
        FeelHit(m_registry, ShellHit{.body = enemyBody, .shooter = otherBody});
        EXPECT_FALSE(GetSenses().suspiciousPlace.has_value());

        FeelHit(m_registry, ShellHit{.body = enemyBody, .shooter = playerBody});
        EXPECT_EQ(GetSenses().suspiciousPlace, glm::vec3(0.0f, 0.0f, 50.0f));
    }
}
