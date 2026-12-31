#include "Gameplay/GroundShapes.h"

#include <glm/common.hpp>
#include <glm/geometric.hpp>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <limits>

namespace SmallCaliber::Gameplay
{
    float CalculateDistance(glm::vec2 place, const FootprintPart& shape)
    {
        const glm::vec2 way = place - shape.middle;
        if (shape.radius > 0.0f)
            return std::max(glm::length(way) - shape.radius, 0.0f);

        // Counter-clockwise from above, and Z grows downwards.
        const glm::vec2 right(std::cos(shape.heading), -std::sin(shape.heading));
        const glm::vec2 down(-right.y, right.x);
        const glm::vec2 turned(glm::dot(way, right), glm::dot(way, down));

        return glm::length(glm::max(glm::abs(turned) - shape.size * 0.5f, glm::vec2(0.0f)));
    }

    float CalculateDistance(glm::vec2 place, glm::vec2 start, glm::vec2 end)
    {
        const glm::vec2 side = end - start;
        const float length = glm::dot(side, side);
        const float way = length > 0.0f ? std::clamp(glm::dot(place - start, side) / length, 0.0f, 1.0f) : 0.0f;

        return glm::distance(place, start + side * way);
    }

    float CalculateDistanceToLine(glm::vec2 place, Outline outline)
    {
        float shortest = std::numeric_limits<float>::max();
        for (std::size_t index = 0; index < outline.size(); ++index)
            shortest = std::min(shortest, CalculateDistance(place, outline[index], outline[(index + 1) % outline.size()]));

        return shortest;
    }

    // Counts how often a line to the right crosses the outline.
    bool IsInside(glm::vec2 place, Outline outline)
    {
        bool isInside = false;
        for (std::size_t index = 0; index < outline.size(); ++index)
        {
            const glm::vec2 start = outline[index];
            const glm::vec2 end = outline[(index + 1) % outline.size()];
            if ((start.y > place.y) != (end.y > place.y) &&
                place.x < start.x + (end.x - start.x) * (place.y - start.y) / (end.y - start.y))
                isInside = !isInside;
        }

        return isInside;
    }
}
