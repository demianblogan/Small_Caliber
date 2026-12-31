#include "Gameplay/TankDriving.h"
#include "Gameplay/TankGun.h"
#include "Gameplay/TankRig.h"
#include "Gameplay/TankTurret.h"
#include "World/Components.h"

#include <glm/geometric.hpp>
#include <glm/trigonometric.hpp>
#include <glm/vec4.hpp>
#include <gtest/gtest.h>

#include <vector>

namespace SmallCaliber::Gameplay
{
    namespace
    {
        constexpr float Tick = 1.0f / 60.0f; // In seconds
        constexpr float MuzzleHeight = 1.5f;
        constexpr float MuzzleDistance = 3.0f;
    }

    class TankGunTests : public testing::Test
    {
    protected:
        TankGunTests()
        {
            m_registry.emplace<TankGun>(m_tank).isFiring = true;
            m_registry.emplace<TankDrive>(m_tank);
            m_registry.emplace<TankTurret>(m_tank);
            m_registry.emplace<World::Placement>(m_tank);
            TankRig& rig = m_registry.emplace<TankRig>(m_tank);
            rig.muzzleHeight = MuzzleHeight;
            rig.muzzleDistance = MuzzleDistance;
            m_registry.emplace<Physics::BodyHandle>(m_tank, m_physics.AddMovingBox(Physics::Box{}));
        }

        void RunTicks(int count)
        {
            for (int tick = 0; tick < count; ++tick)
                m_shotCount += FireGuns(m_registry, m_physics, Tick, m_shells).size();
        }

        [[nodiscard]] glm::vec3 FindShell() const
        {
            Renderer::Scene scene;
            m_shells.Collect(Renderer::ModelHandle{}, 1.0f, scene);

            return glm::vec3(scene.objects.at(0).transform[3]);
        }

        entt::registry m_registry;
        Physics::PhysicsWorld m_physics;
        FlyingShells m_shells;
        std::size_t m_shotCount = 0;
        const entt::entity m_tank = m_registry.create();
    };

    TEST_F(TankGunTests, GunFiresAgainWhenItIsLoaded)
    {
        RunTicks(1);
        EXPECT_EQ(m_shells.GetCount(), 1);
        RunTicks(59);
        EXPECT_EQ(m_shells.GetCount(), 1);
        RunTicks(1); // One second is over
        EXPECT_EQ(m_shells.GetCount(), 2);
        EXPECT_EQ(m_shotCount, 2);
    }

    TEST_F(TankGunTests, BarrelJumpsBackAndReturnsBeforeTheNextShot)
    {
        RunTicks(1);
        const TankGun& gun = m_registry.get<TankGun>(m_tank);
        EXPECT_FLOAT_EQ(CalculateBarrelShift(gun.recoil), 0.0f); // It starts from its place

        RunTicks(4);
        EXPECT_GT(CalculateBarrelShift(gun.recoil), 0.3f);
        RunTicks(30);
        EXPECT_FLOAT_EQ(CalculateBarrelShift(gun.recoil), 0.0f);
    }

    TEST_F(TankGunTests, GunIsSilentWithoutAnOrderAndLoads)
    {
        RunTicks(1);
        EXPECT_FLOAT_EQ(CalculateReloading(m_registry, m_tank), 1.0f);

        m_registry.get<TankGun>(m_tank).isFiring = false;
        RunTicks(30);
        EXPECT_NEAR(CalculateReloading(m_registry, m_tank), 0.5f, 1e-3f);
        RunTicks(60);
        EXPECT_FLOAT_EQ(CalculateReloading(m_registry, m_tank), 0.0f);
        EXPECT_EQ(m_shells.GetCount(), 1);
    }

    TEST_F(TankGunTests, ShellStartsAtTheEndOfTheBarrel)
    {
        m_registry.get<TankTurret>(m_tank).heading = glm::radians(90.0f); // To -X
        RunTicks(1);

        EXPECT_NEAR(glm::distance(FindShell(), glm::vec3(-MuzzleDistance, MuzzleHeight, 0.0f)), 0.0f, 1e-3f);
    }

    TEST_F(TankGunTests, ShellReachesTheGroundWhereItIsAimedAt)
    {
        m_registry.get<TankGun>(m_tank).shellWay = 9.0f;
        RunTicks(1);

        std::vector<ShellHit> hits;
        for (int tick = 0; tick < 30 && hits.empty(); ++tick)
            hits = m_shells.Update(m_physics, Tick);

        ASSERT_EQ(hits.size(), 1);
        EXPECT_NEAR(glm::distance(hits.at(0).position, glm::vec3(0.0f, 0.0f, -9.0f)), 0.0f, 1e-3f);
    }

    TEST_F(TankGunTests, ShellDoesNotStartBehindAWallInTheBarrel)
    {
        m_physics.AddObstacle(Physics::Box{.position = glm::vec3(0.0f, 0.0f, -2.2f), .size = glm::vec2(4.0f, 0.4f)});
        RunTicks(1);
        EXPECT_NEAR(FindShell().z, -2.0f, 0.02f);

        m_shells.Update(m_physics, Tick);
        EXPECT_NEAR(FindShell().z, -2.0f, 0.02f);
        m_shells.Update(m_physics, Tick);
        EXPECT_EQ(m_shells.GetCount(), 0);
    }
}
