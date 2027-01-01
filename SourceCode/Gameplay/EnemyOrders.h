#pragma once

#include "Gameplay/Level.h"

#include <entt/entity/registry.hpp>
#include <glm/vec2.hpp>

#include <cstddef>
#include <vector>

namespace SmallCaliber::Gameplay
{
    // A component: the tank drives along the route that the designer of the level has given to it.
    struct RouteDriving
    {
        std::vector<glm::vec2> points; // The first one is where the tank starts
        bool isEndless = true;         // Otherwise the tank stays at the last point
        bool isClosed = false;         // From the last point to the first one. Otherwise an endless route goes back and forth

        // What has been done of it.
        std::size_t goal = 0; // The point to which the tank drives
        bool isGoingBack = false;
        bool isFinished = false;
        float timeSinceOrder = 0.0f; // Since the tank has got its last goal, in seconds
    };

    // For an enemy with a route.
    [[nodiscard]] RouteDriving CreateRouteDriving(const EnemyPlace& enemy);

    // The tank has left its route and now drives on to the point that was its last goal.
    void ResumeRoute(entt::registry& registry, entt::entity tank);

    // The route begins again.
    void ResetRoute(RouteDriving& route);

    // Tells every tank with a route the next point when it is at the last one. The tank does not stop at the points between,
    // it only does where it has to turn back or stays. A patrol does not wait long for a tank that stands in its way. A point
    // that cannot be reached is left out as soon as the tank is as near to it as possible. Who is Chasing a player has no time
    // for its route. Called before SteerAlongWays().
    void FollowRoutes(entt::registry& registry, float seconds);
}
