#pragma once

#include "Gameplay/DrivingMap.h"
#include "Gameplay/Props.h"

#include <entt/entity/registry.hpp>

#include <vector>

namespace SmallCaliber::Gameplay
{
    // A component of everything that is in the way of tanks: how it lies on the DrivingMap.
    struct DrivingObstacle
    {
        Hindrance hindrance = Hindrance::Closed;
        std::vector<FootprintPart> shapes; // In the world
        bool isOnMap = false;

        std::vector<FootprintPart> movedShapes; // Where it lies now if it was pushed away. Empty if the others are right
        bool isGone = false;
    };

    // Puts everything on the map that still stands, and takes away what was broken or felled since the last call. So nobody
    // who breaks a thing has to think of the map.
    void UpdateDrivingMap(entt::registry& registry, DrivingMap& map);

    // Has to be called before a thing is destroyed, unless it is gone and already off the map.
    void TakeOffMap(DrivingObstacle& obstacle, DrivingMap& map);
}
