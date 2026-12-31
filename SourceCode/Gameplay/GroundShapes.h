#pragma once

#include "Gameplay/Props.h"

#include <glm/vec2.hpp>

#include <span>

namespace SmallCaliber::Gameplay
{
    // Distances on the ground, along X and Z in meters.

    // A closed line through the points.
    using Outline = std::span<const glm::vec2>;

    // To the edge of a part that lies in the world, 0 inside.
    [[nodiscard]] float CalculateDistance(glm::vec2 place, const FootprintPart& shape);

    // To a straight line between two points.
    [[nodiscard]] float CalculateDistance(glm::vec2 place, glm::vec2 start, glm::vec2 end);

    [[nodiscard]] float CalculateDistanceToLine(glm::vec2 place, Outline outline);

    [[nodiscard]] bool IsInside(glm::vec2 place, Outline outline);
}
