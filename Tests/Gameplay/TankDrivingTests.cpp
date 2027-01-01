#include "Core/Math/Angle.h"
#include "Gameplay/TankDriving.h"
#include "Gameplay/TankRig.h"
#include "Physics/PhysicsWorld.h"
#include "World/Components.h"

#include <glm/geometric.hpp>
#include <glm/trigonometric.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <numbers>

namespace SmallCaliber::Gameplay
{
    namespace
    {
        constexpr float Tolerance = 0.01f;
        constexpr float TickSeconds = 1.0f / 60.0f;
        constexpr float LevelLength = 200.0f;
        constexpr glm::vec2 HullSize(2.4f, 4.2f);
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
            Restart(0.0f);
        }

        // A new level with nothing but a new tank in its middle.
        void Restart(float heading)
        {
            m_registry.clear();
            m_physics = Physics::PhysicsWorld();
            constexpr float Edge = LevelLength * 0.5f;
            constexpr std::array Corners{glm::vec2(-Edge, -Edge), glm::vec2(Edge, -Edge), glm::vec2(Edge, Edge),
                                         glm::vec2(-Edge, Edge)};
            m_physics.AddBorder(Corners);

            m_tank = m_registry.create();
            m_registry.emplace<World::Placement>(m_tank).heading = heading;
            m_registry.emplace<TankDrive>(m_tank);
            m_registry.emplace<TankTracks>(m_tank);
            m_registry.emplace<Physics::BodyHandle>(
                m_tank, m_physics.AddMovingBox(Physics::Box{.size = HullSize, .heading = heading}));
        }

        void AddObstacle(const Physics::Box& box)
        {
            m_physics.AddObstacle(box);
        }

        void Drive(const glm::vec2& direction, int ticks)
        {
            GetDrive().moveDirection = direction;
            for (int tick = 0; tick < ticks; ++tick)
            {
                DriveTanks(m_registry, m_physics, TickSeconds);
                m_physics.Step(TickSeconds);
                MoveTanks(m_registry, m_physics, TickSeconds);
            }
        }

        TankDrive& GetDrive()
        {
            return m_registry.get<TankDrive>(m_tank);
        }

        [[nodiscard]] const World::Placement& GetPlacement() const
        {
            return m_registry.get<World::Placement>(m_tank);
        }

        [[nodiscard]] const TankTracks& GetTracks() const
        {
            return m_registry.get<TankTracks>(m_tank);
        }

    private:
        entt::registry m_registry;
        Physics::PhysicsWorld m_physics;
        entt::entity m_tank = entt::null;
    };

    TEST_F(TankDrivingTests, HullTurnsToTheOrderedHeadingOnTheSpot)
    {
        GetDrive().orderedHeading = QuarterTurn;
        Drive(glm::vec2(0.0f), 180);

        EXPECT_NEAR(GetPlacement().heading, QuarterTurn, Tolerance);
        EXPECT_LT(glm::length(GetPlacement().position), Tolerance);
    }

    TEST_F(TankDrivingTests, WhoDrivesBackwardsTurnsRoundOnTheWay)
    {
        Drive(Down, 60);
        EXPECT_TRUE(GetDrive().isReversing);

        GetDrive().orderedHeading = QuarterTurn * 2.0f;
        Drive(Down, 240);
        EXPECT_FALSE(GetDrive().isReversing);
        EXPECT_NEAR(GetDrive().speed, GetDrive().handling.maxSpeed, Tolerance);
        EXPECT_GT(GetPlacement().position.z, 0.0f); // Still down on the screen

        // Without the order it goes on forwards.
        GetDrive().orderedHeading.reset();
        Drive(Down, 30);
        EXPECT_FALSE(GetDrive().isReversing);
    }

    TEST_F(TankDrivingTests, DrivesWhereTheKeysPointOnTheScreen)
    {
        for (const glm::vec2& direction : {Up, Left, Right, glm::normalize(Up + Right)})
        {
            Restart(0.0f);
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
        Restart(1.0f);
        Drive(glm::vec2(0.0f), 60);

        EXPECT_FLOAT_EQ(GetPlacement().heading, 1.0f);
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

        Restart(0.0f);
        Drive(calculateDirection(115.0f), 1);
        EXPECT_TRUE(GetDrive().isReversing);

        Restart(0.0f);
        GetDrive().isReversing = true;
        Drive(calculateDirection(105.0f), 1);
        EXPECT_TRUE(GetDrive().isReversing);
    }

    TEST_F(TankDrivingTests, TurnTakesTheShortWay)
    {
        Restart(glm::radians(170.0f));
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
        Drive(Right, 60 * 30);

        // The front touches the edge.
        EXPECT_NEAR(GetPlacement().position.x, (LevelLength - HullSize.y) * 0.5f, 0.05f);
    }

    TEST_F(TankDrivingTests, WallStopsTheTank)
    {
        AddObstacle(Physics::Box{.position = glm::vec3(0.0f, 0.0f, -20.0f), .size = glm::vec2(10.0f, 1.0f)});
        Drive(Up, 300);

        EXPECT_NEAR(GetPlacement().position.z, -19.5f + HullSize.y * 0.5f, 0.05f);
        EXPECT_NEAR(GetPlacement().position.x, 0.0f, 0.05f);
        EXPECT_NEAR(GetPlacement().heading, 0.0f, Tolerance);
        EXPECT_LT(GetDrive().speed, 1.0f);

        // Away from the wall, without losing time.
        const float start = GetPlacement().position.z;
        Drive(Down, 30);
        EXPECT_GT(GetPlacement().position.z, start + 1.0f);
    }

    TEST_F(TankDrivingTests, DoesNotShakeAtAWall)
    {
        AddObstacle(Physics::Box{.position = glm::vec3(0.0f, 0.0f, -10.0f), .size = glm::vec2(100.0f, 1.0f)});
        Drive(Up, 180);

        const glm::vec3 start = GetPlacement().position;
        for (int tick = 0; tick < 60; ++tick)
        {
            Drive(Up, 1);
            EXPECT_NEAR(glm::distance(GetPlacement().position, start), 0.0f, 0.005f);
            EXPECT_NEAR(GetPlacement().heading, 0.0f, 0.001f);
        }
    }

    TEST_F(TankDrivingTests, SlidesAlongATurnedWall)
    {
        // From the lower left to the upper right.
        AddObstacle(Physics::Box{
            .position = glm::vec3(0.0f, 0.0f, -10.0f), .size = glm::vec2(40.0f, 1.0f), .heading = QuarterTurn / 2.0f});
        Drive(Up, 120);
        const glm::vec3 start = GetPlacement().position;
        Drive(Up, 60);

        const glm::vec3 way = GetPlacement().position - start;
        EXPECT_NEAR(way.x, -way.z, 0.05f);
        EXPECT_GT(glm::length(way), GetDrive().handling.maxSpeed * 0.4f);
        EXPECT_LT(glm::length(way), GetDrive().handling.maxSpeed * 0.75f);
        EXPECT_NEAR(GetPlacement().heading, 0.0f, 0.05f); // It still points to where the player wants to go
    }

    TEST_F(TankDrivingTests, TurnsNextToAWall)
    {
        AddObstacle(Physics::Box{.position = glm::vec3(0.0f, 0.0f, -10.0f), .size = glm::vec2(100.0f, 1.0f)});
        Drive(Up, 180);
        Drive(Right, 120);

        EXPECT_NEAR(GetPlacement().heading, -QuarterTurn, Tolerance);
        EXPECT_GT(GetPlacement().position.x, 5.0f);
        EXPECT_GT(GetPlacement().position.z, -9.5f + HullSize.x * 0.5f - 0.05f); // Not inside the wall
    }

    TEST_F(TankDrivingTests, GetsOutOfANarrowPlace)
    {
        // Three walls around the tank. The place is too narrow to turn in it.
        AddObstacle(Physics::Box{.position = glm::vec3(-2.0f, 0.0f, -10.0f), .size = glm::vec2(1.0f, 12.0f)});
        AddObstacle(Physics::Box{.position = glm::vec3(2.0f, 0.0f, -10.0f), .size = glm::vec2(1.0f, 12.0f)});
        AddObstacle(Physics::Box{.position = glm::vec3(0.0f, 0.0f, -16.0f), .size = glm::vec2(5.0f, 1.0f)});
        Drive(Up, 180);
        EXPECT_LT(GetPlacement().position.z, -12.0f);

        for (const glm::vec2& direction : {Right, Left, glm::normalize(Up + Right), glm::normalize(Down + Left)})
        {
            Drive(direction, 90);
            EXPECT_LT(std::abs(GetPlacement().position.x), 0.4f);
            EXPECT_LT(std::abs(GetPlacement().heading), 0.4f);
        }

        Drive(Down, 240);
        EXPECT_GT(GetPlacement().position.z, 0.0f);
    }

    TEST_F(TankDrivingTests, DoesNotCatchOnTheEdgeBetweenTwoWalls)
    {
        // The tank drives along two walls that stand in one line, and presses against them.
        AddObstacle(Physics::Box{.position = glm::vec3(5.0f, 0.0f, -5.0f), .size = glm::vec2(20.0f, 1.0f)});
        AddObstacle(Physics::Box{.position = glm::vec3(25.0f, 0.0f, -5.0f), .size = glm::vec2(20.0f, 1.0f)});
        Drive(glm::normalize(Up + Right), 60 * 6);

        EXPECT_GT(GetPlacement().position.x, 16.0f);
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
