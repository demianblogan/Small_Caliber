#include "Editor/RouteChanges.h"

#include "Editor/LevelChanges.h"
#include "Gameplay/GroundShapes.h"

#include <cassert>
#include <limits>

namespace SmallCaliber::Editor
{
    using Gameplay::EnemyOrder;
    using Gameplay::EnemyPlace;

    std::vector<glm::vec2> CollectRoutePoints(const EnemyPlace& enemy)
    {
        std::vector<glm::vec2> points{enemy.place};
        points.append_range(enemy.route);
        if (enemy.isRouteClosed)
            points.push_back(enemy.place);

        return points;
    }

    void AddRoutePoint(EnemyPlace& enemy, glm::vec2 place, EnemyOrder order)
    {
        if (!Gameplay::NeedsRoute(enemy.order))
            enemy.order = order;
        enemy.route.push_back(RoundPlace(place));
    }

    std::size_t InsertRoutePoint(EnemyPlace& enemy, glm::vec2 place)
    {
        assert(!enemy.route.empty());

        const std::vector<glm::vec2> points = CollectRoutePoints(enemy);
        std::size_t nearest = 0;
        float shortest = std::numeric_limits<float>::max();
        for (std::size_t index = 0; index + 1 < points.size(); ++index)
            if (const float distance = Gameplay::CalculateDistance(place, points[index], points[index + 1]);
                distance < shortest)
            {
                shortest = distance;
                nearest = index;
            }

        // The first piece begins at the tank, so its end is point 0.
        enemy.route.insert(enemy.route.begin() + static_cast<std::ptrdiff_t>(nearest), RoundPlace(place));

        return nearest;
    }

    void DeleteRoutePoint(EnemyPlace& enemy, std::size_t point)
    {
        assert(point < enemy.route.size());

        enemy.route.erase(enemy.route.begin() + static_cast<std::ptrdiff_t>(point));
        if (enemy.route.empty())
            SetOrder(enemy, EnemyOrder::Stand);
    }

    void SetOrder(EnemyPlace& enemy, EnemyOrder order)
    {
        enemy.order = order;
        if (!Gameplay::NeedsRoute(order))
            enemy.route.clear();
        if (order != EnemyOrder::Patrol)
            enemy.isRouteClosed = false;
    }
}
