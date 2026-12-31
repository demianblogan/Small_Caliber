#pragma once

#include "Gameplay/DrivingMap.h"

#include <glm/vec2.hpp>

#include <vector>

namespace SmallCaliber::Gameplay
{
    // Straight pieces from the place of a tank to its goal, in X and Z.
    struct Way
    {
        std::vector<glm::vec2> points; // With the start and the end. Empty if the tank cannot leave its place at all

        // False if nothing leads to the goal. The way then ends as near to it as a tank can get.
        bool isComplete = false;
    };

    // The way that a tank likes best: short, but rather around a fence or a brook than through it if the detour is small,
    // see DrivingMap::GetCost(). If the start or the goal is closed, the nearest open place counts.
    [[nodiscard]] Way FindWay(const DrivingMap& map, glm::vec2 start, glm::vec2 goal);

    [[nodiscard]] float CalculateLength(const Way& way);
}
