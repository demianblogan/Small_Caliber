#include "Core/Math/Angle.h"
#include "Gameplay/TankDriving.h"
#include "Gameplay/TankRig.h"
#include "World/Components.h"

#include <glm/geometric.hpp>
#include <glm/vec3.hpp>
#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <numbers>

namespace SmallCaliber::Gameplay
{
    namespace
    {
        constexpr float Tolerance = 0.01f;
        constexpr float TickSeconds = 1.0f / 60.0f;
        constexpr World::LevelSize Level{.width = 200.0f, .depth = 200.0f};
        constexpr float QuarterTurn = std::numbers::pi_v<float> / 2.0f;

        constexpr glm::vec2 Up(0.0f, 1.0f);
        constexpr glm::vec2 Down(0.0f, -1.0f);
        constexpr glm::vec2 Left(-1.0f, 0.0f);
        constexpr glm::vec2 Right(1.0f, 0.0f);
    }

    // One tank in the middle of a large level that points up on the screen.
    class TankDrivingTests : public testing::Test
    {
    protected:
        TankDrivingTests()
        {
            m_registry.emplace<World::Placement>(m_tank);
            m_registry.emplace<TankDrive>(m_tank);
            m_registry.emplace<TankTracks>(m_tank);
        }

        void Drive(const glm::vec2& direction, int ticks)
        {
            GetDrive().moveDirection = direction;
            for (int tick = 0; tick < ticks; ++tick)
                DriveTanks(m_registry, Level, TickSeconds);
        }

        TankDrive& GetDrive()
        {
            return m_registry.get<TankDrive>(m_tank);
        }

        World::Placement& GetPlacement()
        {
            return m_registry.get<World::Placement>(m_tank);
        }

        [[nodiscard]] const TankTracks& GetTracks() const
        {
            return m_registry.get<TankTracks>(m_tank);
        }

    private:
        entt::registry m_registry;
        entt::entity m_tank = m_registry.create();
    };

    TEST_F(TankDrivingTests, DrivesWhereTheKeysPointOnTheScreen)
    {
        for (const glm::vec2& direction : {Up, Left, Right, glm::normalize(Up + Right)})
        {
            GetPlacement() = World::Placement{};
            GetDrive() = TankDrive{};
            Drive(direction, 120); // The turn is done by now
            const glm::vec3 start = GetPlacement().position;
            Drive(direction, 60);

            // In one second as far as the full speed says. Up on the screen is -Z.
            const glm::vec3 way = GetPlacement().position - start;
            EXPECT_NEAR(way.x, direction.x * GetDrive().handling.maxSpeed, Tolerance);
            EXPECT_NEAR(way.z, -direction.y * GetDrive().handling.maxSpeed, Tolerance);
        }
    }

    TEST_F(TankDrivingTests, SpeedGrowsAndFallsAtItsOwnRates)
    {
        const TankHandling handling;

        Drive(Up, 6);
        EXPECT_NEAR(GetDrive().speed, handling.acceleration * 0.1f, Tolerance);

        Drive(Up, 120);
        EXPECT_FLOAT_EQ(GetDrive().speed, handling.maxSpeed);

        Drive(glm::vec2(0.0f), 6);
        EXPECT_NEAR(GetDrive().speed, handling.maxSpeed - handling.braking * 0.1f, Tolerance);

        Drive(glm::vec2(0.0f), 60);
        EXPECT_EQ(GetDrive().speed, 0.0f);
    }

    TEST_F(TankDrivingTests, StandingTankKeepsItsHeading)
    {
        GetPlacement().heading = 1.0f;
        Drive(glm::vec2(0.0f), 60);

        EXPECT_EQ(GetPlacement().heading, 1.0f);
        EXPECT_EQ(GetPlacement().position, glm::vec3(0.0f));
    }

    TEST_F(TankDrivingTests, SmallTurnIsAnArc)
    {
        Drive(Up, 120);
        float lowestSpeed = GetDrive().speed;
        for (int tick = 0; tick < 60; ++tick)
        {
            Drive(glm::normalize(Up + Right), 1);
            lowestSpeed = std::min(lowestSpeed, GetDrive().speed);
        }

        EXPECT_GT(lowestSpeed, GetDrive().handling.maxSpeed * 0.5f);
        EXPECT_NEAR(GetPlacement().heading, -QuarterTurn / 2.0f, Tolerance);
    }

    TEST_F(TankDrivingTests, SharpTurnBrakesTheTank)
    {
        Drive(Up, 120);
        float lowestSpeed = GetDrive().speed;
        for (int tick = 0; tick < 120; ++tick)
        {
            Drive(Right, 1);
            lowestSpeed = std::min(lowestSpeed, GetDrive().speed);
        }

        EXPECT_LT(lowestSpeed, GetDrive().handling.maxSpeed * 0.4f);
        EXPECT_GE(lowestSpeed, 0.0f);
        EXPECT_NEAR(GetPlacement().heading, -QuarterTurn, Tolerance);
    }

    TEST_F(TankDrivingTests, DrivesBackwardsWithoutTurningAround)
    {
        Drive(Up, 120);
        const float farthest = GetPlacement().position.z;
        Drive(Down, 60);

        EXPECT_EQ(GetPlacement().heading, 0.0f);
        EXPECT_FLOAT_EQ(GetDrive().speed, -GetDrive().handling.reverseSpeed);
        EXPECT_GT(GetPlacement().position.z, farthest + 1.0f);
    }

    TEST_F(TankDrivingTests, DrivesBackwardsInAnArc)
    {
        Drive(glm::normalize(Down + Right), 120);
        const glm::vec3 start = GetPlacement().position;
        Drive(glm::normalize(Down + Right), 60);

        // The rear points down and to the right, so the front points up and to the left.
        const glm::vec3 way = GetPlacement().position - start;
        EXPECT_NEAR(GetPlacement().heading, QuarterTurn / 2.0f, Tolerance);
        EXPECT_NEAR(glm::length(way), GetDrive().handling.reverseSpeed, Tolerance);
        EXPECT_NEAR(way.x, way.z, Tolerance);
        EXPECT_GT(way.x, 0.0f);
    }

    TEST_F(TankDrivingTests, OrderToTheSideBringsTheFrontForwardAgain)
    {
        Drive(Down, 60);
        ASSERT_LT(GetDrive().speed, 0.0f);

        Drive(Right, 120);
        EXPECT_NEAR(GetPlacement().heading, -QuarterTurn, Tolerance);
        EXPECT_FLOAT_EQ(GetDrive().speed, GetDrive().handling.maxSpeed);
    }

    TEST_F(TankDrivingTests, KeepsItsMindAtTheLimitOfReversing)
    {
        const auto calculateDirection = [](float degrees)
        { return glm::vec2(-std::sin(glm::radians(degrees)), std::cos(glm::radians(degrees))); };

        Drive(calculateDirection(105.0f), 1);
        EXPECT_FALSE(GetDrive().isReversing);

        GetPlacement().heading = 0.0f;
        Drive(calculateDirection(115.0f), 1);
        EXPECT_TRUE(GetDrive().isReversing);

        GetPlacement().heading = 0.0f;
        Drive(calculateDirection(105.0f), 1);
        EXPECT_TRUE(GetDrive().isReversing);
    }

    TEST_F(TankDrivingTests, TurnTakesTheShortWay)
    {
        GetPlacement().heading = glm::radians(170.0f);
        Drive(glm::vec2(std::sin(glm::radians(170.0f)), std::cos(glm::radians(170.0f))), 3); // To -170 degrees

        // The turn goes on through 180 degrees, and not back through 0.
        const float turned = Core::CalculateTurn(glm::radians(170.0f), GetPlacement().heading);
        EXPECT_NEAR(turned, GetDrive().handling.turnSpeed * 0.05f, Tolerance);
    }

    TEST_F(TankDrivingTests, HalfOfTheStickIsHalfOfTheSpeed)
    {
        Drive(Up * 0.5f, 120);

        EXPECT_NEAR(GetDrive().speed, GetDrive().handling.maxSpeed * 0.5f, Tolerance);
    }

    TEST_F(TankDrivingTests, StaysInTheLevel)
    {
        Drive(Right, 60 * 60);

        EXPECT_LT(GetPlacement().position.x, Level.width * 0.5f);
        EXPECT_GT(GetPlacement().position.x, Level.width * 0.5f - 5.0f);
    }

    TEST_F(TankDrivingTests, TracksRunAsFarAsTheTankDrives)
    {
        Drive(Up, 60);
        EXPECT_NEAR(GetTracks().distances[LeftSide], -GetPlacement().position.z, Tolerance);
        EXPECT_EQ(GetTracks().distances[LeftSide], GetTracks().distances[RightSide]);
        EXPECT_LT(GetTracks().previousDistances[LeftSide], GetTracks().distances[LeftSide]);

        Drive(glm::vec2(0.0f), 60);
        EXPECT_EQ(GetTracks().previousDistances, GetTracks().distances);
    }

    TEST_F(TankDrivingTests, TracksRunAgainstEachOtherInATurn)
    {
        Drive(Right, 6);

        // The tank turns clockwise and hardly drives yet: the left side goes forward, the right one backwards.
        EXPECT_GT(GetTracks().distances[LeftSide], 0.0f);
        EXPECT_LT(GetTracks().distances[RightSide], 0.0f);

        const float difference = GetTracks().distances[LeftSide] - GetTracks().distances[RightSide];
        EXPECT_NEAR(difference, -GetPlacement().heading * 2.0f * GetTracks().distanceFromMiddle, Tolerance);
    }
}
