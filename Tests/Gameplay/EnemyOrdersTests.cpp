#include "Gameplay/DrivingMap.h"
#include "Gameplay/EnemyOrders.h"
#include "Gameplay/TankDriving.h"
#include "Gameplay/WayDriving.h"
#include "Physics/PhysicsWorld.h"
#include "World/Components.h"

#include <glm/geometric.hpp>
#include <glm/vec3.hpp>
#include <gtest/gtest.h>

#include <algorithm>
#include <cstddef>
#include <vector>

namespace SmallCaliber::Gameplay
{
    // A tank on an open level of 80 x 80 m around the origin.
    class EnemyOrdersTests : public testing::Test
    {
    protected:
        static constexpr float TickSeconds = 1.0f / 60.0f;

        void AddTank(const EnemyPlace& enemy)
        {
            const glm::vec3 position(enemy.place.x, 0.0f, enemy.place.y);
            m_tank = m_registry.create();
            m_registry.emplace<World::Placement>(m_tank, World::Placement{.position = position});
            m_registry.emplace<TankDrive>(m_tank, TankDrive{.handling = {.maxSpeed = 6.0f}});
            m_registry.emplace<Physics::BodyHandle>(
                m_tank, m_physics.AddMovingBox(Physics::Box{.position = position, .size = {2.42f, 4.21f}}));
            m_registry.emplace<RouteDriving>(m_tank, CreateRouteDriving(enemy));
        }

        // Returns the order in which the tank has come to the places.
        std::vector<std::size_t> Drive(const std::vector<glm::vec2>& places, float seconds)
        {
            std::vector<std::size_t> visited;
            for (float time = 0.0f; time < seconds; time += TickSeconds)
            {
                FollowRoutes(m_registry, TickSeconds);
                SteerAlongWays(m_registry, m_map, {}, TickSeconds);
                DriveTanks(m_registry, m_physics, TickSeconds);
                m_physics.Step(TickSeconds);
                MoveTanks(m_registry, m_physics, TickSeconds);

                if (time > 2.0f)
                    m_lowestSpeed = std::min(m_lowestSpeed, m_registry.get<TankDrive>(m_tank).speed);
                for (std::size_t index = 0; index < places.size(); ++index)
                    if (glm::distance(GetPlace(), places[index]) < 3.0f && (visited.empty() || visited.back() != index))
                        visited.push_back(index);
            }

            return visited;
        }

        [[nodiscard]] glm::vec2 GetPlace() const
        {
            const glm::vec3 position = m_registry.get<World::Placement>(m_tank).position;

            return glm::vec2(position.x, position.z);
        }

        entt::registry m_registry;
        Physics::PhysicsWorld m_physics;
        DrivingMap m_map{std::vector<glm::vec2>{{-40.0f, -40.0f}, {40.0f, -40.0f}, {40.0f, 40.0f}, {-40.0f, 40.0f}}, {}};
        entt::entity m_tank = entt::null;
        float m_lowestSpeed = 100.0f; // After the start
    };

    TEST_F(EnemyOrdersTests, ClosedPatrolGoesRoundWithoutStopping)
    {
        const std::vector<glm::vec2> places{{0.0f, 0.0f}, {0.0f, -20.0f}, {20.0f, -20.0f}, {20.0f, 0.0f}};
        AddTank(EnemyPlace{.place = places[0],
                           .order = EnemyOrder::Patrol,
                           .route = {places.begin() + 1, places.end()},
                           .isRouteClosed = true});
        const std::vector<std::size_t> visited = Drive(places, 40.0f);

        ASSERT_GE(visited.size(), 9u);
        for (std::size_t index = 0; index < visited.size(); ++index)
            EXPECT_EQ(visited[index], index % places.size()) << index;
        EXPECT_GT(m_lowestSpeed, 1.5f);
    }

    TEST_F(EnemyOrdersTests, OpenPatrolGoesBackAndForth)
    {
        const std::vector<glm::vec2> places{{0.0f, 0.0f}, {0.0f, -15.0f}, {15.0f, -15.0f}};
        AddTank(EnemyPlace{.place = places[0], .order = EnemyOrder::Patrol, .route = {places.begin() + 1, places.end()}});
        const std::vector<std::size_t> visited = Drive(places, 40.0f);

        ASSERT_GE(visited.size(), 6u);
        const std::vector<std::size_t> expected{0, 1, 2, 1, 0, 1};
        EXPECT_TRUE(std::ranges::equal(expected, std::vector(visited.begin(), visited.begin() + 6)));
    }

    TEST_F(EnemyOrdersTests, TankStaysAtTheEndOfItsWay)
    {
        AddTank(EnemyPlace{.place = {0.0f, 0.0f}, .order = EnemyOrder::DriveTo, .route = {{0.0f, -15.0f}, {15.0f, -15.0f}}});
        Drive({}, 15.0f);

        EXPECT_TRUE(m_registry.get<RouteDriving>(m_tank).isFinished);
        EXPECT_FLOAT_EQ(m_registry.get<TankDrive>(m_tank).speed, 0.0f);
        EXPECT_LT(glm::distance(GetPlace(), glm::vec2(15.0f, -15.0f)), 0.7f);
    }

    TEST_F(EnemyOrdersTests, PointThatCannotBeReachedDoesNotEndThePatrol)
    {
        m_map.Add(Hindrance::Closed, FootprintPart{.middle = {0.0f, -20.0f}, .size = {16.0f, 16.0f}});
        const std::vector<glm::vec2> places{{0.0f, 0.0f}, {20.0f, 0.0f}};
        AddTank(EnemyPlace{
            .place = places[0], .order = EnemyOrder::Patrol, .route = {{0.0f, -20.0f}, places[1]}, .isRouteClosed = true});
        const std::vector<std::size_t> visited = Drive(places, 60.0f);

        EXPECT_GE(visited.size(), 4u);
    }

    TEST_F(EnemyOrdersTests, RouteBeginsAgain)
    {
        AddTank(EnemyPlace{.place = {0.0f, 0.0f}, .order = EnemyOrder::DriveTo, .route = {{0.0f, -10.0f}}});
        Drive({}, 10.0f);
        auto& route = m_registry.get<RouteDriving>(m_tank);
        ASSERT_TRUE(route.isFinished);

        ResetRoute(route);
        FollowRoutes(m_registry, TickSeconds);
        EXPECT_FALSE(route.isFinished);
        EXPECT_EQ(m_registry.get<WayDriving>(m_tank).goal, glm::vec2(0.0f, -10.0f));
    }
}
