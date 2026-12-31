#pragma once

#include "Gameplay/DrivingMap.h"
#include "Gameplay/WaySearch.h"

#include <entt/entity/registry.hpp>
#include <glm/vec2.hpp>

#include <cstdint>
#include <vector>

namespace SmallCaliber::Gameplay
{
    // A component: the tank drives by itself to a place, X and Z, and loses the component when it is there. If nothing leads
    // to the place, it stops as near to it as it can get.
    struct WayDriving
    {
        glm::vec2 goal{0.0f};
        bool isPassing = false; // The tank will drive on from there, so it does not brake

        // Found by SteerAlongWays(), again when something on the level has changed or the tank was pushed off.
        Way way;
        float passedLength = 0.0f; // Of the way
        bool isSearchNeeded = true;
        float timeSinceSearch = 0.0f; // In seconds
        std::uint32_t mapVersion = 0; // Of the search
    };

    // The points of a way that still lie ahead after so many meters.
    [[nodiscard]] std::vector<glm::vec2> CollectRest(const Way& way, float passedLength);

    // Gives the order to every tank with WayDriving where to drive in this tick. Called before DriveTanks().
    //
    // A tank always drives to a point some meters ahead on its way. So it cuts the corners and drives in arcs, but only where
    // the ground allows it. It turns its front to the way even if the goal is behind it, and brakes in time.
    void SteerAlongWays(entt::registry& registry, const DrivingMap& map, float seconds);
}
