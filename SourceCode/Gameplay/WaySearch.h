#pragma once

#include "Gameplay/DrivingMap.h"

#include <glm/vec2.hpp>

#include <limits>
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
    //
    // A search that finds nothing looks at the whole level. With a longest cost it gives up earlier.
    [[nodiscard]] Way FindWay(const DrivingMap& map, glm::vec2 start, glm::vec2 goal,
                              float longestCost = std::numeric_limits<float>::max());

    // How long a straight line between two places seems to a tank, see DrivingMap::GetCost(), or ClosedLine if something is in
    // the way. Goes through every cell that the line touches: with samples it would cut off the corners of rocks.
    inline constexpr float ClosedLine = std::numeric_limits<float>::max();
    [[nodiscard]] float CalculateLineCost(const DrivingMap& map, glm::vec2 from, glm::vec2 to);

    [[nodiscard]] float CalculateLength(const Way& way);

    // The point after so many meters of the way, or its end. The way must not be empty.
    [[nodiscard]] glm::vec2 FindPoint(const Way& way, float length);
}
