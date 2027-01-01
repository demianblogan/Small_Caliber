#include "Gameplay/Enemy.h"
#include "Gameplay/EnemyGunnery.h"
#include "Gameplay/EnemySenses.h"
#include "Gameplay/TankDriving.h"
#include "Gameplay/TankGun.h"
#include "Gameplay/TankRig.h"
#include "Gameplay/TankTurret.h"
#include "Gameplay/TankWreck.h"
#include "World/Components.h"

#include <glm/trigonometric.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <gtest/gtest.h>

namespace SmallCaliber::Gameplay
{
    // The enemy stands in the middle, its barrel points to -Z, and the player is there.
    class EnemyGunneryTests : public testing::Test
    {
    protected:
        EnemyGunneryTests()
        {
            m_registry.emplace<Enemy>(m_enemy);
            m_registry.emplace<World::Placement>(m_enemy);
            m_registry.emplace<TankRig>(m_enemy).muzzleDistance = 2.0f;
            m_registry.emplace<TankDrive>(m_enemy).handling.shellRange = 20.0f;
            m_registry.emplace<TankTurret>(m_enemy);
            m_registry.emplace<TankGun>(m_enemy);
            m_registry.emplace<EnemyGunner>(m_enemy).mayFire = true;
            m_registry.emplace<EnemySenses>(m_enemy);
            SetPlayer(glm::vec3(0.0f, 0.0f, -12.0f));
        }

        void SetPlayer(const glm::vec3& place)
        {
            EnemySenses& senses = m_registry.get<EnemySenses>(m_enemy);
            senses.isPlayerNoticed = true;
            senses.suspiciousPlace = place;
        }

        // Whether the gun has the order after this time.
        bool IsFiringAfter(float seconds)
        {
            constexpr float Tick = 0.1f;

            for (float time = 0.0f; time < seconds - Tick * 0.5f; time += Tick)
                OrderEnemyFire(m_registry, m_physics, Tick);

            return m_registry.get<TankGun>(m_enemy).isFiring;
        }

        entt::registry m_registry;
        Physics::PhysicsWorld m_physics;
        const entt::entity m_enemy = m_registry.create();
    };

    TEST_F(EnemyGunneryTests, CrewNeedsAMomentBeforeItFires)
    {
        EXPECT_FALSE(IsFiringAfter(0.3f));
        EXPECT_TRUE(IsFiringAfter(0.4f));
        EXPECT_FLOAT_EQ(m_registry.get<TankGun>(m_enemy).shellWay.value_or(0.0f), 15.0f);

        // Out of sight for a moment: no shots, but the crew is still ready.
        EnemySenses& senses = m_registry.get<EnemySenses>(m_enemy);
        senses.isPlayerNoticed = false;
        EXPECT_FALSE(IsFiringAfter(0.1f));
        senses.isPlayerNoticed = true;
        EXPECT_TRUE(IsFiringAfter(0.1f));

        // Forgotten: it needs the moment again.
        senses = EnemySenses{};
        EXPECT_FALSE(IsFiringAfter(0.1f));
        SetPlayer(glm::vec3(0.0f, 0.0f, -12.0f));
        EXPECT_FALSE(IsFiringAfter(0.3f));
    }

    TEST_F(EnemyGunneryTests, ScoutOutsideThePictureDoesNotBeginTheFight)
    {
        const auto look = [&](const glm::vec3& target)
        {
            const Renderer::Camera camera{.position = target + glm::vec3(0.0f, 36.0f, 20.0f), .target = target};
            LetSeenEnemiesFire(m_registry, camera, 16.0f / 9.0f);
        };
        const auto forget = [&]
        {
            m_registry.get<EnemySenses>(m_enemy) = EnemySenses{.ranges = EnemyRanges{.shotRadius = 20.0f}};
            EXPECT_FALSE(IsFiringAfter(0.1f));
            SetPlayer(glm::vec3(0.0f, 0.0f, -12.0f));
        };

        forget();
        look(glm::vec3(0.0f, 0.0f, -60.0f));
        EXPECT_FALSE(IsFiringAfter(2.0f));

        // Seen once, it goes on. But it needs its moment.
        look(glm::vec3(0.0f));
        EXPECT_FALSE(IsFiringAfter(0.3f));
        look(glm::vec3(0.0f, 0.0f, -60.0f));
        EXPECT_TRUE(IsFiringAfter(0.4f));

        // The player has fired.
        forget();
        LetEnemiesFireBack(m_registry, glm::vec3(0.0f, 0.0f, -30.0f)); // Too far away to be heard
        EXPECT_FALSE(IsFiringAfter(1.0f));
        LetEnemiesFireBack(m_registry, glm::vec3(0.0f, 0.0f, -12.0f));
        EXPECT_TRUE(IsFiringAfter(1.0f));

        // Other kinds fire from everywhere.
        forget();
        m_registry.get<Enemy>(m_enemy).kind = EnemyKind::Grunt;
        EXPECT_TRUE(IsFiringAfter(1.0f));
    }

    TEST_F(EnemyGunneryTests, CrewWaitsForTheTurret)
    {
        TankTurret& turret = m_registry.get<TankTurret>(m_enemy);
        turret.heading = glm::radians(10.0f);
        EXPECT_FALSE(IsFiringAfter(1.0f));
        turret.heading = glm::radians(180.0f);
        EXPECT_FALSE(IsFiringAfter(0.1f));
        turret.heading = glm::radians(1.0f);
        EXPECT_TRUE(IsFiringAfter(0.1f));
    }

    TEST_F(EnemyGunneryTests, NobodyFiresFartherThanTheShellFlies)
    {
        SetPlayer(glm::vec3(0.0f, 0.0f, -23.0f));
        EXPECT_FALSE(IsFiringAfter(1.0f));
        SetPlayer(glm::vec3(0.0f, 0.0f, -21.0f));
        EXPECT_TRUE(IsFiringAfter(0.1f));
        EXPECT_FLOAT_EQ(m_registry.get<TankGun>(m_enemy).shellWay.value_or(0.0f), 22.0f);
    }

    TEST_F(EnemyGunneryTests, FenceIsNoReasonToWaitButARockIs)
    {
        const glm::vec2 size(4.0f, 0.5f);
        m_physics.AddTarget(Physics::Box{.position = glm::vec3(0.0f, 0.0f, -5.0f), .size = size});
        EXPECT_TRUE(IsFiringAfter(1.0f));

        m_physics.AddObstacle(Physics::Box{.position = glm::vec3(0.0f, 0.0f, -7.0f), .size = size});
        EXPECT_FALSE(IsFiringAfter(0.1f));
    }

    TEST_F(EnemyGunneryTests, CrewFiresAtWhoHidesBehindSandbags)
    {
        m_physics.AddObstacle(Physics::Box{.position = glm::vec3(0.0f, 0.0f, -9.0f), .size = glm::vec2(4.0f, 0.5f)},
                              Physics::ObstacleHeight::Cover);

        EXPECT_TRUE(IsFiringAfter(1.0f));
    }

    TEST_F(EnemyGunneryTests, NobodyFiresAtAFriend)
    {
        const entt::entity friendTank = m_registry.create();
        m_registry.emplace<Enemy>(friendTank);
        World::Placement& placement = m_registry.emplace<World::Placement>(friendTank);

        placement.position = glm::vec3(1.5f, 0.0f, -6.0f);
        EXPECT_FALSE(IsFiringAfter(1.0f));
        placement.position = glm::vec3(0.0f, 0.0f, -16.0f); // Close behind the player
        EXPECT_FALSE(IsFiringAfter(0.1f));
        placement.position = glm::vec3(3.0f, 0.0f, -6.0f);
        EXPECT_TRUE(IsFiringAfter(0.1f));
        placement.position = glm::vec3(0.0f, 0.0f, 4.0f);
        EXPECT_TRUE(IsFiringAfter(0.1f));
    }

    TEST_F(EnemyGunneryTests, NobodyFiresThroughAWreck)
    {
        const entt::entity wreck = m_registry.create();
        m_registry.emplace<TankWreck>(wreck);
        World::Placement& placement = m_registry.emplace<World::Placement>(wreck);

        placement.position = glm::vec3(1.0f, 0.0f, -6.0f);
        EXPECT_FALSE(IsFiringAfter(1.0f));
        placement.position = glm::vec3(0.0f, 0.0f, -16.0f); // Behind the player it bothers nobody
        EXPECT_TRUE(IsFiringAfter(0.1f));
    }
}
