#include "Core/Math/RandomGenerator.h"
#include "Gameplay/DrivingMap.h"
#include "Gameplay/TankDriving.h"
#include "Gameplay/TankTraffic.h"
#include "Gameplay/WayDriving.h"
#include "Physics/PhysicsWorld.h"
#include "World/Components.h"

#include <glm/common.hpp>
#include <glm/geometric.hpp>
#include <glm/trigonometric.hpp>
#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

namespace SmallCaliber::Gameplay
{
    // Several Scouts on a level of 80 x 80 m around the origin, with the real physics.
    class TankTrafficTests : public testing::Test
    {
    protected:
        static constexpr float TickSeconds = 1.0f / 60.0f;

        void AddWall(glm::vec2 middle, glm::vec2 size)
        {
            m_map.Add(Hindrance::Closed, FootprintPart{.middle = middle, .size = size});
            m_physics.AddObstacle(Physics::Box{.position = glm::vec3(middle.x, 0.0f, middle.y), .size = size});
        }

        entt::entity AddTank(glm::vec2 place, float headingInDegrees)
        {
            const glm::vec3 position(place.x, 0.0f, place.y);
            const float heading = glm::radians(headingInDegrees);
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

        // With its front to the goal.
        entt::entity SendTank(glm::vec2 place, glm::vec2 goal)
        {
            const glm::vec2 way = goal - place;
            const entt::entity tank = AddTank(place, glm::degrees(std::atan2(-way.x, -way.y)));
            m_registry.emplace<WayDriving>(tank, WayDriving{.goal = goal});

            return tank;
        }

        [[nodiscard]] glm::vec2 GetPlace(entt::entity tank) const
        {
            const glm::vec3 position = m_registry.get<World::Placement>(tank).position;

            return glm::vec2(position.x, position.z);
        }

        void Tick()
        {
            SteerAlongWays(m_registry, m_map, m_bridges, TickSeconds);
            DriveTanks(m_registry, m_physics, TickSeconds);
            m_physics.Step(TickSeconds);
            MoveTanks(m_registry, m_physics, TickSeconds);

            int tanksOnBridge = 0;
            for (const auto [tank, drive] : m_registry.view<const TankDrive>().each())
            {
                m_lostSpeed += drive.lostSpeed;
                for (const World::Bridge& bridge : m_bridges)
                    tanksOnBridge += std::abs(World::FindPlaceOnBridge(bridge, GetPlace(tank)).x) < bridge.length * 0.5f;
            }
            m_mostTanksOnBridge = std::max(m_mostTanksOnBridge, tanksOnBridge);
        }

        // Until all have arrived. Returns the seconds.
        float DriveAll(float longestTime)
        {
            for (float time = 0.0f; time < longestTime; time += TickSeconds)
            {
                Tick();
                if (m_registry.view<WayDriving>().size() == 0)
                    return time;
            }

            for (const entt::entity tank : m_registry.view<WayDriving>())
                ADD_FAILURE() << "Not arrived: " << GetPlace(tank).x << ", " << GetPlace(tank).y;
            return longestTime;
        }

        // A river from the top to the bottom at X = 0, with a bridge in its middle.
        void AddRiver()
        {
            m_bridges = {World::Bridge{}};
            AddWall({0.0f, -21.2f}, {8.0f, 37.6f});
            AddWall({0.0f, 21.2f}, {8.0f, 37.6f});
            AddWall({0.0f, -2.4f}, {12.0f, 0.3f});
            AddWall({0.0f, 2.4f}, {12.0f, 0.3f});
        }

        entt::registry m_registry;
        Physics::PhysicsWorld m_physics;
        std::vector<World::Bridge> m_bridges;
        DrivingMap m_map{std::vector<glm::vec2>{{-40.0f, -40.0f}, {40.0f, -40.0f}, {40.0f, 40.0f}, {-40.0f, 40.0f}}, {}};
        float m_lostSpeed = 0.0f; // By collisions, summed up
        int m_mostTanksOnBridge = 0;
    };

    TEST_F(TankTrafficTests, TanksThatMeetPassEachOther)
    {
        const entt::entity left = SendTank({-25.0f, 0.0f}, {25.0f, 0.0f});
        const entt::entity right = SendTank({25.0f, 0.0f}, {-25.0f, 0.0f});

        EXPECT_LT(DriveAll(30.0f), 14.0f); // 50 m at 6 m/s are 8.3 s
        EXPECT_LT(m_lostSpeed, 0.5f);
        EXPECT_LT(glm::distance(GetPlace(left), glm::vec2(25.0f, 0.0f)), 0.7f);
        EXPECT_LT(glm::distance(GetPlace(right), glm::vec2(-25.0f, 0.0f)), 0.7f);
    }

    TEST_F(TankTrafficTests, CrossingWaysAreNoProblem)
    {
        SendTank({-25.0f, 0.0f}, {25.0f, 0.0f});
        SendTank({0.0f, 25.0f}, {0.0f, -25.0f});
        SendTank({25.0f, 3.0f}, {-25.0f, 3.0f});
        SendTank({3.0f, -25.0f}, {3.0f, 25.0f});

        EXPECT_LT(DriveAll(60.0f), 25.0f);
        EXPECT_LT(m_lostSpeed, 10.0f);
    }

    TEST_F(TankTrafficTests, TankThatStandsIsDrivenAround)
    {
        AddTank({0.0f, 0.0f}, 0.0f);
        SendTank({-25.0f, 0.0f}, {25.0f, 0.0f});

        EXPECT_LT(DriveAll(30.0f), 13.0f);
        EXPECT_LT(m_lostSpeed, 0.5f);
    }

    TEST_F(TankTrafficTests, TankMakesRoomForAPlayer)
    {
        const entt::entity player = AddTank({20.0f, 0.0f}, 90.0f);
        const entt::entity enemy = SendTank({-20.0f, 0.0f}, {25.0f, 0.0f});
        for (int tick = 0; tick < 60 * 8; ++tick)
        {
            m_registry.get<TankDrive>(player).moveDirection = {GetPlace(player).x > -30.0f ? -1.0f : 0.0f, 0.0f};
            Tick();
        }
        EXPECT_LT(m_lostSpeed, 0.5f);
        EXPECT_GT(GetPlace(enemy).x, 0.0f);
        EXPECT_NEAR(GetPlace(player).y, 0.0f, 0.2f);
    }

    TEST_F(TankTrafficTests, TakenGoalIsReachedAsNearAsPossible)
    {
        AddTank({20.0f, 0.0f}, 0.0f);
        const entt::entity first = SendTank({-20.0f, 0.0f}, {20.0f, 0.0f});
        const entt::entity second = SendTank({-20.0f, 8.0f}, {20.0f, 0.0f});

        DriveAll(30.0f);
        EXPECT_LT(glm::distance(GetPlace(first), glm::vec2(20.0f, 0.0f)), 8.0f);
        EXPECT_LT(glm::distance(GetPlace(second), glm::vec2(20.0f, 0.0f)), 8.0f);
    }

    TEST_F(TankTrafficTests, NarrowLaneIsLeftToOneOfThem)
    {
        AddWall({0.0f, -21.0f}, {24.0f, 38.0f});
        AddWall({0.0f, 21.0f}, {24.0f, 38.0f}); // 4 m between them
        SendTank({-25.0f, 0.0f}, {25.0f, 0.0f});
        SendTank({25.0f, 0.0f}, {-25.0f, 0.0f});

        DriveAll(60.0f);
    }

    TEST_F(TankTrafficTests, TankWaitsUntilTheOnlyWayIsFree)
    {
        AddWall({0.0f, -21.0f}, {8.0f, 38.0f});
        AddWall({0.0f, 21.0f}, {8.0f, 38.0f});
        const entt::entity player = AddTank({0.0f, 0.0f}, 90.0f);
        const entt::entity enemy = SendTank({-20.0f, 0.0f}, {20.0f, 0.0f});
        for (int tick = 0; tick < 60 * 12; ++tick)
            Tick();
        EXPECT_LT(GetPlace(enemy).x, -3.0f);
        EXPECT_GT(m_registry.get<WayDriving>(enemy).waitedTime, 4.0f);

        for (int tick = 0; tick < 60 * 4; ++tick)
        {
            m_registry.get<TankDrive>(player).moveDirection = {GetPlace(player).x < 15.0f ? 1.0f : 0.0f, 0.0f};
            Tick();
        }
        DriveAll(20.0f);
        EXPECT_GT(GetPlace(enemy).x, 12.0f);
    }

    TEST_F(TankTrafficTests, BridgeIsCrossedOneByOne)
    {
        AddRiver();
        SendTank({-20.0f, 0.0f}, {25.0f, 6.0f});
        SendTank({-27.0f, 0.0f}, {25.0f, 0.0f});
        SendTank({20.0f, 0.0f}, {-25.0f, 6.0f});
        SendTank({27.0f, 0.0f}, {-25.0f, 0.0f});

        EXPECT_LT(DriveAll(90.0f), 50.0f);
        EXPECT_EQ(m_mostTanksOnBridge, 1);
        EXPECT_LT(m_lostSpeed, 15.0f);
    }

    TEST_F(TankTrafficTests, GateIsNoTrapForManyTanks)
    {
        AddWall({0.0f, -21.25f}, {5.0f, 37.5f});
        AddWall({0.0f, 21.25f}, {5.0f, 37.5f}); // 5 m between them
        for (int number = 0; number < 4; ++number)
        {
            const float place = -9.0f + 6.0f * static_cast<float>(number);
            SendTank({-22.0f, place}, {25.0f, -place});
            SendTank({22.0f, place}, {-25.0f, -place});
        }

        EXPECT_LT(DriveAll(90.0f), 60.0f);
    }

    TEST_F(TankTrafficTests, WedgedTankGetsOutForward)
    {
        // The map knows nothing of what stands behind the tank and at its corners.
        AddWall({30.0f, 30.0f}, {1.0f, 1.0f});
        m_physics.AddObstacle(Physics::Box{.position = glm::vec3(0.0f, 0.0f, 2.5f), .size = {3.0f, 0.6f}});
        m_physics.AddObstacle(Physics::Box{.position = glm::vec3(-1.8f, 0.0f, 0.0f), .size = {0.6f, 4.0f}});
        m_physics.AddObstacle(Physics::Box{.position = glm::vec3(1.8f, 0.0f, 0.0f), .size = {0.6f, 4.0f}});
        const entt::entity tank = AddTank({0.0f, 0.0f}, 0.0f);
        m_registry.emplace<WayDriving>(tank, WayDriving{.goal = {-15.0f, 0.0f}});

        DriveAll(40.0f);
        EXPECT_LT(glm::distance(GetPlace(tank), glm::vec2(-15.0f, 0.0f)), 2.5f);
    }

    TEST_F(TankTrafficTests, NobodyDrivesOntoTheBridgeOfAPlayer)
    {
        AddRiver();
        const entt::entity player = AddTank({3.0f, 0.0f}, 90.0f);
        const entt::entity enemy = SendTank({-25.0f, 0.0f}, {25.0f, 0.0f});
        for (int tick = 0; tick < 60 * 10; ++tick)
        {
            m_registry.get<TankDrive>(player).moveDirection = {0.0f, 0.0f};
            Tick();
        }
        EXPECT_LT(GetPlace(enemy).x, -7.0f);

        for (int tick = 0; tick < 60 * 5; ++tick)
        {
            m_registry.get<TankDrive>(player).moveDirection = {GetPlace(player).x < 15.0f ? 1.0f : 0.0f, 0.0f};
            Tick();
        }
        DriveAll(30.0f);
        EXPECT_GT(GetPlace(enemy).x, 18.0f);
    }

    TEST_F(TankTrafficTests, ManyTanksDriveForALongTimeWithoutAJam)
    {
        constexpr float Duration = 240.0f; // In seconds
        constexpr std::array Rocks{glm::vec2(-20.0f, -15.0f), glm::vec2(-15.0f, 14.0f), glm::vec2(-29.0f, 4.0f),
                                   glm::vec2(18.0f, -12.0f),  glm::vec2(26.0f, 9.0f),   glm::vec2(17.0f, 20.0f)};

        AddRiver();
        for (const glm::vec2 rock : Rocks)
        {
            m_map.Add(Hindrance::Closed, FootprintPart{.middle = rock, .radius = 2.0f});
            m_physics.AddRoundObstacle(glm::vec3(rock.x, 0.0f, rock.y), 2.0f);
        }

        struct Trip
        {
            entt::entity tank = entt::null;
            float time = 0.0f;
        };

        Core::RandomGenerator random(5);
        std::vector<Trip> trips;
        for (int number = 0; number < 6; ++number)
            trips.push_back(Trip{.tank = AddTank({number % 2 == 0 ? -35.0f : 35.0f, -20.0f + 8.0f * number}, 0.0f)});

        int arrivals = 0;
        float longestTrip = 0.0f;
        for (float time = 0.0f; time < Duration; time += TickSeconds)
        {
            for (Trip& trip : trips)
            {
                trip.time += TickSeconds;
                longestTrip = std::max(longestTrip, trip.time);
                if (m_registry.all_of<WayDriving>(trip.tank))
                    continue;

                ++arrivals;
                // Not at the bridge itself, there a tank would be in the way.
                const float side = random.Generate(0.0f, 1.0f) < 0.5f ? -1.0f : 1.0f;
                const glm::vec2 goal(random.Generate(12.0f, 36.0f) * side, random.Generate(-36.0f, 36.0f));
                m_registry.emplace<WayDriving>(trip.tank, WayDriving{.goal = goal});
                trip.time = 0.0f;
            }
            Tick();
        }
        EXPECT_GT(arrivals, 80);
        EXPECT_LT(longestTrip, 60.0f);
        EXPECT_EQ(m_mostTanksOnBridge, 1);
    }

    TEST_F(TankTrafficTests, StuckTankDrivesBackAndGoesOn)
    {
        // Nobody has told the map of this wall.
        const Physics::BodyHandle wall =
            m_physics.AddObstacle(Physics::Box{.position = glm::vec3(0.0f), .size = {1.0f, 3.0f}});
        const entt::entity tank = SendTank({-10.0f, 0.0f}, {15.0f, 0.0f});
        float lowestSpeed = 0.0f;
        for (int tick = 0; tick < 60 * 6; ++tick)
        {
            Tick();
            lowestSpeed = std::min(lowestSpeed, m_registry.get<TankDrive>(tank).speed);
        }
        EXPECT_LT(lowestSpeed, -3.0f);

        m_physics.SetObstacleActive(wall, false);
        DriveAll(20.0f);
        EXPECT_LT(glm::distance(GetPlace(tank), glm::vec2(15.0f, 0.0f)), 0.7f);
    }
}
