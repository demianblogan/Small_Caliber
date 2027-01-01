#include "Gameplay/EnemyOrders.h"

#include "Gameplay/EnemyChase.h"
#include "Gameplay/WayDriving.h"
#include "World/Components.h"

#include <glm/geometric.hpp>

#include <cassert>

namespace SmallCaliber::Gameplay
{
    namespace
    {
        // Whether the tank drives on without a stop when it is at its goal.
        bool IsPassingGoal(const RouteDriving& route)
        {
            const bool isAtEnd = route.goal + 1 == route.points.size() || (route.isGoingBack && route.goal == 0);

            return !isAtEnd || (route.isEndless && route.isClosed);
        }

        void ChooseNextGoal(RouteDriving& route)
        {
            const bool isLast = route.goal + 1 == route.points.size();
            if (isLast && !route.isEndless)
            {
                route.isFinished = true;
                return;
            }
            if (route.isClosed)
            {
                route.goal = isLast ? 0 : route.goal + 1;
                return;
            }

            if (isLast)
                route.isGoingBack = true;
            else if (route.goal == 0)
                route.isGoingBack = false;
            route.goal = route.isGoingBack ? route.goal - 1 : route.goal + 1;
        }
    }

    RouteDriving CreateRouteDriving(const EnemyPlace& enemy)
    {
        assert(enemy.order != EnemyOrder::Stand && !enemy.route.empty());

        RouteDriving route{.points = {enemy.place},
                           .isEndless = enemy.order == EnemyOrder::Patrol,
                           .isClosed = enemy.order == EnemyOrder::Patrol && enemy.isRouteClosed};
        route.points.insert(route.points.end(), enemy.route.begin(), enemy.route.end());

        return route;
    }

    void ResumeRoute(entt::registry& registry, entt::entity tank)
    {
        RouteDriving& route = registry.get<RouteDriving>(tank);
        route.timeSinceOrder = 0.0f;
        registry.emplace_or_replace<WayDriving>(
            tank, WayDriving{.goal = route.points[route.goal], .isPassing = !route.isFinished && IsPassingGoal(route)});
    }

    void ResetRoute(RouteDriving& route)
    {
        route.goal = 0;
        route.isGoingBack = false;
        route.isFinished = false;
        route.timeSinceOrder = 0.0f;
    }

    void FollowRoutes(entt::registry& registry, float seconds)
    {
        constexpr float PassingDistance = 2.5f; // In meters: here the tank begins to turn to the next point
        constexpr float LongestWait = 8.0f;     // In seconds, behind a tank that does not leave
        constexpr float ShortestPause = 1.0f;   // In seconds. If no point can be reached, the search does not run all the time

        for (const auto [tank, route, placement] :
             registry.view<RouteDriving, const World::Placement>(entt::exclude<Chasing>).each())
        {
            route.timeSinceOrder += seconds;
            if (route.isFinished)
                continue;

            const glm::vec2 place(placement.position.x, placement.position.z);
            const WayDriving* driving = registry.try_get<const WayDriving>(tank);
            const bool isDriving = driving != nullptr;
            const bool isAtStart = !isDriving && route.goal == 0 && !route.isGoingBack;
            const bool isPassing =
                isDriving && IsPassingGoal(route) && glm::distance(place, route.points[route.goal]) < PassingDistance;
            const bool hasGivenUp = isDriving && route.isEndless && driving->waitedTime > LongestWait;
            const bool hasStopped = hasGivenUp || (!isDriving && route.timeSinceOrder >= ShortestPause);
            if (!isAtStart && !isPassing && !hasStopped)
                continue;

            ChooseNextGoal(route);
            route.timeSinceOrder = 0.0f;
            if (!route.isFinished)
                registry.emplace_or_replace<WayDriving>(
                    tank, WayDriving{.goal = route.points[route.goal], .isPassing = IsPassingGoal(route)});
        }
    }
}
