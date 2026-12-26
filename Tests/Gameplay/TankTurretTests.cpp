#include "Gameplay/TankDriving.h"
#include "Gameplay/TankTurret.h"
#include "World/Components.h"

#include <glm/trigonometric.hpp>
#include <gtest/gtest.h>

namespace SmallCaliber::Gameplay
{
    namespace
    {
        constexpr float Tolerance = 0.001f;
        constexpr float TickSeconds = 1.0f / 60.0f;
    }

    // One tank at (10, 20) that points up on the screen, with the default turret: half a turn takes half a second.
    class TankTurretTests : public testing::Test
    {
    protected:
        TankTurretTests()
        {
            m_registry.emplace<World::Placement>(m_tank, World::Placement{.position = glm::vec3(10.0f, 0.0f, 20.0f)});
            m_registry.emplace<TankDrive>(m_tank);
            m_registry.emplace<TankTurret>(m_tank);
        }

        // The place is counted from the tank.
        void Aim(float x, float z, int ticks)
        {
            GetTurret().aimPoint = glm::vec3(10.0f + x, 1.5f, 20.0f + z);
            for (int tick = 0; tick < ticks; ++tick)
                Tick();
        }

        void Tick()
        {
            TurnTurrets(m_registry, TickSeconds);
        }

        TankTurret& GetTurret()
        {
            return m_registry.get<TankTurret>(m_tank);
        }

        World::Placement& GetPlacement()
        {
            return m_registry.get<World::Placement>(m_tank);
        }

    private:
        entt::registry m_registry;
        entt::entity m_tank = m_registry.create();
    };

    TEST_F(TankTurretTests, LooksAtThePoint)
    {
        Aim(-5.0f, 0.0f, 60);
        EXPECT_NEAR(GetTurret().heading, glm::radians(90.0f), Tolerance);

        Aim(3.0f, -3.0f, 60);
        EXPECT_NEAR(GetTurret().heading, glm::radians(-45.0f), Tolerance);
    }

    TEST_F(TankTurretTests, TurnsAtItsOwnSpeed)
    {
        Aim(-5.0f, 0.0f, 5);
        EXPECT_NEAR(GetTurret().heading, glm::radians(30.0f), Tolerance);
        EXPECT_NEAR(InterpolateHeading(GetTurret(), 0.5f), glm::radians(27.0f), Tolerance);
    }

    TEST_F(TankTurretTests, TakesTheShorterWay)
    {
        GetTurret().heading = glm::radians(170.0f);
        Aim(1.0f, 5.0f, 1); // At about -169 degrees

        EXPECT_NEAR(GetTurret().heading, glm::radians(176.0f), Tolerance);
        Aim(1.0f, 5.0f, 1);
        EXPECT_NEAR(GetTurret().heading, glm::radians(-178.0f), Tolerance);
        EXPECT_NEAR(InterpolateHeading(GetTurret(), 0.5f), glm::radians(179.0f), Tolerance);
    }

    TEST_F(TankTurretTests, HullTurnsBelowIt)
    {
        Aim(-5.0f, 0.0f, 60);
        GetPlacement().heading = glm::radians(-120.0f);
        Aim(-5.0f, 0.0f, 1);

        EXPECT_NEAR(GetTurret().heading, glm::radians(90.0f), Tolerance);
    }

    TEST_F(TankTurretTests, StaysWithoutADirection)
    {
        Aim(-5.0f, 0.0f, 60);
        Aim(0.1f, 0.1f, 60); // On the tank itself
        EXPECT_NEAR(GetTurret().heading, glm::radians(90.0f), Tolerance);

        GetTurret().aimPoint.reset();
        Tick();
        EXPECT_NEAR(GetTurret().heading, glm::radians(90.0f), Tolerance);
    }
}
