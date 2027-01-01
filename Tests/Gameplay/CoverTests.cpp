#include "Gameplay/Cover.h"
#include "Gameplay/FlyingShells.h"
#include "Gameplay/TankDriving.h"
#include "Gameplay/TankGun.h"
#include "Gameplay/TankRig.h"
#include "Gameplay/TankTurret.h"
#include "World/Components.h"

#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <gtest/gtest.h>

#include <optional>
#include <vector>

namespace SmallCaliber::Gameplay
{
    // A tank in the middle with its barrel to -Z, and sandbags in front of it.
    class CoverTests : public testing::Test
    {
    protected:
        CoverTests()
        {
            m_registry.emplace<TankGun>(m_tank).isFiring = true;
            m_registry.emplace<TankDrive>(m_tank).handling.shellRange = 20.0f;
            m_registry.emplace<TankTurret>(m_tank);
            m_registry.emplace<World::Placement>(m_tank);
            TankRig& rig = m_registry.emplace<TankRig>(m_tank);
            rig.muzzleHeight = 1.5f;
            rig.muzzleDistance = 3.0f;
            m_registry.emplace<Physics::BodyHandle>(m_tank, m_physics.AddMovingBox(Physics::Box{.size = {2.4f, 4.2f}}));
        }

        Physics::BodyHandle AddSandbags(float distance)
        {
            return m_physics.AddObstacle(
                Physics::Box{.position = glm::vec3(0.0f, 0.0f, -distance), .size = glm::vec2(5.4f, 0.55f)},
                Physics::ObstacleHeight::Cover);
        }

        // Fires once and returns where the shell ends.
        ShellHit Fire(std::optional<float> way = std::nullopt)
        {
            constexpr float Tick = 1.0f / 60.0f; // In seconds

            m_registry.get<TankGun>(m_tank).shellWay = way;
            static_cast<void>(FireGuns(m_registry, m_physics, Tick, m_shells));
            for (int tick = 0; tick < 120; ++tick)
                if (const std::vector<ShellHit> hits = m_shells.Update(m_physics, Tick); !hits.empty())
                    return hits.front();

            return ShellHit{};
        }

        entt::registry m_registry;
        Physics::PhysicsWorld m_physics;
        FlyingShells m_shells;
        const entt::entity m_tank = m_registry.create();
    };

    TEST_F(CoverTests, ShellFliesOverTheCoverOfItsTank)
    {
        AddSandbags(2.6f);
        const Physics::BodyHandle target = m_physics.AddObstacle(Physics::Box{.position = glm::vec3(0.0f, 0.0f, -12.0f)});

        EXPECT_EQ(Fire().body, target);
    }

    TEST_F(CoverTests, MuzzleMayBeBeforeTheCover)
    {
        AddSandbags(3.7f);

        EXPECT_NEAR(Fire(15.0f).position.z, -15.0f, 0.01f);
    }

    TEST_F(CoverTests, FenceIsPassedOnlyFromNear)
    {
        const glm::vec2 size(2.0f, 0.2f);
        m_physics.AddTarget(Physics::Box{.position = glm::vec3(0.0f, 0.0f, -2.5f), .size = size},
                            Physics::ObstacleHeight::Cover);
        const Physics::BodyHandle other = m_physics.AddTarget(
            Physics::Box{.position = glm::vec3(0.0f, 0.0f, -9.0f), .size = size}, Physics::ObstacleHeight::Cover);

        EXPECT_EQ(Fire().body, other);
        EXPECT_TRUE(m_physics.IsSightFree(glm::vec3(0.0f), glm::vec3(0.0f, 0.0f, -12.0f)));
        EXPECT_FALSE(m_physics.FindObstacle(glm::vec3(0.0f), glm::vec3(0.0f, 0.0f, -12.0f)).has_value());
    }

    TEST_F(CoverTests, CoverFartherAwayIsHit)
    {
        const Physics::BodyHandle sandbags = AddSandbags(8.0f);

        EXPECT_EQ(Fire().body, sandbags);
    }

    TEST_F(CoverTests, OnlyTheCoverOfTheTankIsPassed)
    {
        AddSandbags(2.6f);
        const Physics::BodyHandle others = AddSandbags(10.0f);

        EXPECT_EQ(Fire().body, others);
    }

    TEST_F(CoverTests, WhoAimsAtItsCoverHitsIt)
    {
        const Physics::BodyHandle sandbags = AddSandbags(3.9f);

        EXPECT_EQ(Fire(4.0f).body, sandbags);
    }

    TEST_F(CoverTests, RockIsNoCover)
    {
        const Physics::BodyHandle rock = m_physics.AddObstacle(Physics::Box{.position = glm::vec3(0.0f, 0.0f, -3.0f)});

        EXPECT_EQ(Fire().body, rock);
    }

    TEST_F(CoverTests, CrewSeesOverCover)
    {
        AddSandbags(5.0f);
        const glm::vec3 end(0.0f, 0.0f, -10.0f);

        EXPECT_TRUE(m_physics.IsSightFree(glm::vec3(0.0f), end));
        EXPECT_TRUE(m_physics.FindObstacle(glm::vec3(0.0f), end).has_value()); // But nobody drives through
    }
}
