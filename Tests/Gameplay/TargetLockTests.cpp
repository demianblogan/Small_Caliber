#include "Gameplay/Enemy.h"
#include "Gameplay/Player.h"
#include "Gameplay/Solid.h"
#include "Gameplay/TankDriving.h"
#include "Gameplay/TankGun.h"
#include "Gameplay/TankRig.h"
#include "Gameplay/TankTurret.h"
#include "Gameplay/TargetLock.h"
#include "Physics/PhysicsWorld.h"
#include "World/Components.h"

#include <entt/entity/registry.hpp>
#include <glm/trigonometric.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <gtest/gtest.h>

namespace SmallCaliber::Gameplay
{
    // The player at the origin looks to -Z, where an enemy stands 10 m away.
    class TargetLockTests : public testing::Test
    {
    protected:
        void SetUp() override
        {
            m_registry.emplace<Player>(m_player);
            m_registry.emplace<TankGun>(m_player, TankGun{.shellWay = 15.0f});
            m_registry.emplace<TankDrive>(m_player);
            m_registry.emplace<TankRig>(m_player, TankRig{.muzzleHeight = 1.3f});
            m_registry.emplace<TankTurret>(m_player);
            m_registry.emplace<World::Placement>(m_player);
            m_registry.emplace<Physics::BodyHandle>(m_player, m_physics.AddMovingBox({.size = glm::vec2(2.0f, 3.0f)}));

            m_registry.emplace<Enemy>(m_enemy);
            const Physics::BodyHandle body =
                m_physics.AddMovingBox({.position = glm::vec3(0.0f, 0.0f, -10.0f), .size = glm::vec2(2.0f, 3.0f)});
            m_registry.emplace<Solid>(m_enemy, Solid{.material = Material::Metal, .bodies = {body}});
        }

        // Long enough for the whole change. Returns the share of the enemy and expects the same one on the player.
        float Wait()
        {
            for (int tick = 0; tick < 20; ++tick)
                UpdateTargetLocks(m_registry, m_physics, 1.0f / 60.0f);
            EXPECT_EQ(GetLockShare(m_registry, m_player, 1.0f), GetLockShare(m_registry, m_enemy, 1.0f));

            return GetLockShare(m_registry, m_enemy, 1.0f);
        }

        entt::registry m_registry;
        Physics::PhysicsWorld m_physics;
        entt::entity m_player = m_registry.create();
        entt::entity m_enemy = m_registry.create();
    };

    TEST_F(TargetLockTests, BarrelHasToPointAtTheEnemy)
    {
        UpdateTargetLocks(m_registry, m_physics, 1.0f / 60.0f);
        EXPECT_GT(GetLockShare(m_registry, m_enemy, 1.0f), 0.0f);
        EXPECT_LT(GetLockShare(m_registry, m_enemy, 1.0f), 0.5f); // It changes softly
        EXPECT_EQ(Wait(), 1.0f);

        m_registry.get<TankTurret>(m_player).heading = glm::radians(20.0f);
        EXPECT_EQ(Wait(), 0.0f);
    }

    TEST_F(TargetLockTests, ShellHasToReachTheEnemy)
    {
        m_registry.get<TankGun>(m_player).shellWay = 6.0f; // The player aims at the ground before the enemy
        EXPECT_EQ(Wait(), 0.0f);
    }

    TEST_F(TargetLockTests, NothingMayStandBetween)
    {
        m_physics.AddObstacle({.position = glm::vec3(0.0f, 0.0f, -5.0f), .size = glm::vec2(4.0f, 1.0f)});
        EXPECT_EQ(Wait(), 0.0f);
    }
}
