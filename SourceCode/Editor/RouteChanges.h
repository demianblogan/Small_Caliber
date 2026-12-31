#pragma once

#include "Gameplay/Level.h"

#include <glm/vec2.hpp>

#include <cstddef>
#include <vector>

namespace SmallCaliber::Editor
{
    // The points between which an enemy drives: its own place first, and again at the end if the route is closed.
    [[nodiscard]] std::vector<glm::vec2> CollectRoutePoints(const Gameplay::EnemyPlace& enemy);

    // All of these change the route of an enemy. The points are the ones of EnemyPlace::route.

    // At the end of the route. A tank that stands gets the order.
    void AddRoutePoint(Gameplay::EnemyPlace& enemy, glm::vec2 place, Gameplay::EnemyOrder order);

    // Into the piece of the route that is nearest to the place. Returns the number of the new point. The enemy needs a route.
    [[nodiscard]] std::size_t InsertRoutePoint(Gameplay::EnemyPlace& enemy, glm::vec2 place);

    // Without its last point the tank stands.
    void DeleteRoutePoint(Gameplay::EnemyPlace& enemy, std::size_t point);

    // The route has to fit to the order: a tank that stands has none, and only a patrol goes round.
    void SetOrder(Gameplay::EnemyPlace& enemy, Gameplay::EnemyOrder order);
}
