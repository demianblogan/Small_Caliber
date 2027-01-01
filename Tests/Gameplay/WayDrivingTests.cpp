#include "Gameplay/TankDriving.h"
#include "Gameplay/WayDriving.h"
#include "Physics/PhysicsWorld.h"
#include "World/Components.h"

#include <glm/common.hpp>
#include <glm/geometric.hpp>
#include <glm/trigonometric.hpp>
#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <vector>

namespace SmallCaliber::Gameplay
{
    // A Scout on a level of 80 x 80 m around the origin, with the real physics.
    class WayDrivingTests : public testing::Test
    {
    protected:
        static constexpr float TickSeconds = 1.0f / 60.0f;

        void AddWall(glm::vec2 middle, glm::vec2 size)
        {
            m_map.Add(Hindrance::Closed, FootprintPart{.middle = middle, .size = size});
            m_walls.push_back(
                m_physics.AddObstacle(Physics::Box{.position = glm::vec3(middle.x, 0.0f, middle.y), .size = size}));
        }

        void AddRock(glm::vec2 middle, float radius)
        {
            m_map.Add(Hindrance::Closed, FootprintPart{.middle = middle, .radius = radius});
            m_physics.AddRoundObstacle(glm::vec3(middle.x, 0.0f, middle.y), radius);
        }

        entt::entity AddTank(glm::vec2 place, float heading)
        {
            const glm::vec3 position(place.x, 0.0f, place.y);
            const entt::entity tank = m_registry.create();
            m_registry.emplace<World::Placement>(tank, World::Placement{.position = position, .heading = heading});
            m_registry.emplace<TankDrive>(tank, TankDrive{.handling = {.maxSpeed = 6.0f,
                                                                       .reverseSpeed = 4.0f,
                                                                       .acceleration = 10.0f,
                                                                       .braking = 18.0f,
                                                                       .turnSpeed = glm::radians(130.0f)}});
            m_registry.emplace<Physics::BodyHandle>(
                tank, m_physics.AddMovingBox(Physics::Box{.position = position, .size = {2.42f, 4.21f}, .heading = heading}));

            return tank;
        }

        [[nodiscard]] glm::vec2 GetPlace(entt::entity tank) const
        {
            const glm::vec3 position = m_registry.get<World::Placement>(tank).position;

            return glm::vec2(position.x, position.z);
        }

        void Tick()
        {
            SteerAlongWays(m_registry, m_map, {}, TickSeconds);
            DriveTanks(m_registry, m_physics, TickSeconds);
            m_physics.Step(TickSeconds);
            MoveTanks(m_registry, m_physics, TickSeconds);
            for (const Physics::BodyHandle wreck : m_wrecks)
                m_physics.LetBePushed(wreck);
        }

        // Returns how many seconds the tank needs until it is there.
        float Drive(entt::entity tank, glm::vec2 goal)
        {
            constexpr int MaxTicks = 60 * 60;

            m_registry.emplace_or_replace<WayDriving>(tank, WayDriving{.goal = goal});
            for (int tick = 0; tick < MaxTicks; ++tick)
            {
                Tick();
                m_lostSpeed += m_registry.get<TankDrive>(tank).lostSpeed;
                m_lowestSpeed = std::min(m_lowestSpeed, m_registry.get<TankDrive>(tank).speed);
                if (!m_registry.all_of<WayDriving>(tank))
                    return static_cast<float>(tick) * TickSeconds;
            }

            ADD_FAILURE() << "The tank does not arrive";
            return 0.0f;
        }

        entt::registry m_registry;
        Physics::PhysicsWorld m_physics;
        std::vector<Physics::BodyHandle> m_walls;
        std::vector<Physics::BodyHandle> m_wrecks;
        DrivingMap m_map{std::vector<glm::vec2>{{-40.0f, -40.0f}, {40.0f, -40.0f}, {40.0f, 40.0f}, {-40.0f, 40.0f}}, {}};
        float m_lostSpeed = 0.0f; // By obstacles, summed up
        float m_lowestSpeed = 0.0f;
    };

    TEST_F(WayDrivingTests, OpenGroundIsCrossedQuicklyAndTheTankStops)
    {
        const entt::entity tank = AddTank({0.0f, 20.0f}, 0.0f);
        const float time = Drive(tank, {0.0f, -10.0f});

        EXPECT_LT(time, 7.0f); // 30 m at 6 m/s are 5 s
        for (int tick = 0; tick < 60; ++tick)
            Tick();
        EXPECT_FLOAT_EQ(m_registry.get<TankDrive>(tank).speed, 0.0f);
        EXPECT_LT(glm::distance(GetPlace(tank), glm::vec2(0.0f, -10.0f)), 0.7f);
    }

    TEST_F(WayDrivingTests, TankTurnsAroundInsteadOfDrivingBackwards)
    {
        const entt::entity tank = AddTank({0.0f, 0.0f}, 0.0f);
        Drive(tank, {1.0f, 30.0f});

        EXPECT_FLOAT_EQ(m_lowestSpeed, 0.0f);
        EXPECT_LT(glm::distance(GetPlace(tank), glm::vec2(1.0f, 30.0f)), 0.7f);
    }

    TEST_F(WayDrivingTests, WallsAreNotTouched)
    {
        AddWall({-10.0f, -5.0f}, {1.0f, 70.0f}); // Open at the lower end
        AddWall({10.0f, 5.0f}, {1.0f, 70.0f});   // Open at the upper end
        const entt::entity tank = AddTank({-20.0f, 0.0f}, 0.0f);
        Drive(tank, {20.0f, 0.0f});

        EXPECT_LT(glm::distance(GetPlace(tank), glm::vec2(20.0f, 0.0f)), 0.7f);
        EXPECT_LT(m_lostSpeed, 1.0f);
    }

    TEST_F(WayDrivingTests, FieldOfRocksIsNoProblemFromAnySide)
    {
        for (int row = -3; row <= 3; ++row)
            for (int column = -3; column <= 3; ++column)
                AddRock(
                    {static_cast<float>(column) * 7.0f + static_cast<float>(row % 2) * 3.0f, static_cast<float>(row) * 7.0f},
                    1.5f);

        const entt::entity tank = AddTank({30.0f, 0.0f}, 0.0f);
        for (int turn = 1; turn <= 12; ++turn)
        {
            const float angle = static_cast<float>(turn) * 2.4f; // Each time to another side
            const glm::vec2 goal = glm::vec2(std::cos(angle), std::sin(angle)) * 30.0f;
            const float length = CalculateLength(FindWay(m_map, GetPlace(tank), goal));
            const float time = Drive(tank, goal);

            EXPECT_LT(glm::distance(GetPlace(tank), goal), 0.7f) << turn;
            EXPECT_LT(time, length / 6.0f * 1.5f + 3.0f) << turn;
        }
        EXPECT_LT(m_lostSpeed, 20.0f);
    }

    TEST_F(WayDrivingTests, NewWallOnTheWayIsNoticed)
    {
        const entt::entity tank = AddTank({0.0f, 30.0f}, 0.0f);
        m_registry.emplace<WayDriving>(tank, WayDriving{.goal = {0.0f, -30.0f}});
        for (int tick = 0; tick < 90; ++tick)
            Tick();
        AddWall({0.0f, 0.0f}, {20.0f, 1.0f});
        for (int tick = 0; tick < 90; ++tick)
            Tick();

        EXPECT_GT(m_registry.get<WayDriving>(tank).way.points.size(), 2u);
        Drive(tank, {0.0f, -30.0f});
        EXPECT_LT(glm::distance(GetPlace(tank), glm::vec2(0.0f, -30.0f)), 0.7f);
    }

    TEST_F(WayDrivingTests, GoalBehindAWallEndsAsNearAsPossible)
    {
        AddWall({0.0f, 0.0f}, {90.0f, 1.0f});
        const entt::entity tank = AddTank({0.0f, 20.0f}, 0.0f);
        Drive(tank, {0.0f, -10.0f});

        EXPECT_NEAR(GetPlace(tank).x, 0.0f, 0.8f);
        EXPECT_NEAR(GetPlace(tank).y, 2.0f, 0.8f);
    }

    TEST_F(WayDrivingTests, OnlyOneTankSearchesInATick)
    {
        const entt::entity first = AddTank({-10.0f, 0.0f}, 0.0f);
        const entt::entity second = AddTank({10.0f, 0.0f}, 0.0f);
        m_registry.emplace<WayDriving>(first, WayDriving{.goal = {-10.0f, -20.0f}});
        m_registry.emplace<WayDriving>(second, WayDriving{.goal = {10.0f, -20.0f}});

        const auto countWaiting = [this]
        {
            int count = 0;
            for (const auto [tank, driving] : m_registry.view<const WayDriving>().each())
                count += driving.isSearchNeeded ? 1 : 0;

            return count;
        };
        Tick();
        EXPECT_EQ(countWaiting(), 1);
        Tick();
        EXPECT_EQ(countWaiting(), 0);
    }

    TEST_F(WayDrivingTests, WreckIsPushedOnlyIfThereIsNoOtherWay)
    {
        const auto addWreck = [&](glm::vec2 place)
        {
            constexpr glm::vec2 Size(4.21f, 2.42f); // Across the way

            m_map.Add(Hindrance::Wreck, FootprintPart{.middle = place, .size = Size});
            m_wrecks.push_back(
                m_physics.AddMovingBox(Physics::Box{.position = glm::vec3(place.x, 0.0f, place.y), .size = Size}));
            m_physics.LetBePushed(m_wrecks.back());
        };
        const auto getZ = [&](std::size_t number) { return m_physics.GetState(m_wrecks[number]).position.z; };

        // The first one lies on open ground, the second one in the only gap of a wall.
        addWreck({0.0f, 15.0f});
        addWreck({0.0f, 0.0f});
        AddWall({-21.5f, 0.0f}, {37.0f, 2.0f});
        AddWall({21.5f, 0.0f}, {37.0f, 2.0f});
        Drive(AddTank({0.0f, 28.0f}, 0.0f), {0.0f, -25.0f});

        EXPECT_NEAR(getZ(0), 15.0f, 0.5f);
        EXPECT_LT(getZ(1), -2.0f);
    }
}
