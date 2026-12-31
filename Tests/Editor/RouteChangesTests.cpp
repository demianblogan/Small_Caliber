#include "Editor/RouteChanges.h"

#include <gtest/gtest.h>

#include <vector>

namespace SmallCaliber::Editor
{
    using Gameplay::EnemyOrder;
    using Gameplay::EnemyPlace;

    namespace
    {
        // A square of 10 x 10 m.
        EnemyPlace CreatePatrol()
        {
            return EnemyPlace{.place = {0.0f, 0.0f},
                              .order = EnemyOrder::Patrol,
                              .route = {{10.0f, 0.0f}, {10.0f, 10.0f}, {0.0f, 10.0f}},
                              .isRouteClosed = true};
        }
    }

    TEST(RouteChangesTests, FirstPointGivesTheOrder)
    {
        EnemyPlace enemy;
        AddRoutePoint(enemy, {3.0f, 4.0f}, EnemyOrder::DriveTo);
        EXPECT_EQ(enemy.order, EnemyOrder::DriveTo);

        AddRoutePoint(enemy, {5.0f, 4.001f}, EnemyOrder::Patrol);
        EXPECT_EQ(enemy.order, EnemyOrder::DriveTo);
        EXPECT_EQ(enemy.route, (std::vector<glm::vec2>{{3.0f, 4.0f}, {5.0f, 4.0f}}));
    }

    TEST(RouteChangesTests, NewPointGoesIntoTheNearestPiece)
    {
        EnemyPlace enemy = CreatePatrol();
        EXPECT_EQ(InsertRoutePoint(enemy, {5.0f, 1.0f}), 0u); // Between the tank and the first point
        EXPECT_EQ(enemy.route.front(), glm::vec2(5.0f, 1.0f));

        enemy = CreatePatrol();
        EXPECT_EQ(InsertRoutePoint(enemy, {9.0f, 5.0f}), 1u);

        enemy = CreatePatrol();
        EXPECT_EQ(InsertRoutePoint(enemy, {1.0f, 5.0f}), 3u); // Between the last point and the tank
        EXPECT_EQ(enemy.route.back(), glm::vec2(1.0f, 5.0f));
    }

    TEST(RouteChangesTests, TankWithoutPointsStands)
    {
        EnemyPlace enemy = CreatePatrol();
        DeleteRoutePoint(enemy, 1);
        EXPECT_EQ(enemy.route, (std::vector<glm::vec2>{{10.0f, 0.0f}, {0.0f, 10.0f}}));
        EXPECT_EQ(enemy.order, EnemyOrder::Patrol);

        DeleteRoutePoint(enemy, 1);
        DeleteRoutePoint(enemy, 0);
        EXPECT_EQ(enemy.order, EnemyOrder::Stand);
        EXPECT_FALSE(enemy.isRouteClosed);
    }

    TEST(RouteChangesTests, RouteFitsToTheOrder)
    {
        EnemyPlace enemy = CreatePatrol();
        SetOrder(enemy, EnemyOrder::DriveTo);
        EXPECT_EQ(enemy.route.size(), 3u);
        EXPECT_FALSE(enemy.isRouteClosed);

        SetOrder(enemy, EnemyOrder::Stand);
        EXPECT_TRUE(enemy.route.empty());
    }
}
