#pragma once

#include "Gameplay/Level.h"

#include <glm/vec2.hpp>

#include <optional>
#include <span>
#include <vector>

namespace SmallCaliber::Gameplay
{
    // A component of every enemy: where it is at home.
    struct EnemyPost
    {
        std::vector<glm::vec2> line; // See CollectPost()
        bool isPursuitEndless = false;
        bool isHolding = false;       // It never leaves its place, see EnemyOrder::Hold
        std::optional<float> heading; // Who stands there looks to this side, see World::Placement
    };

    // The place of an enemy, the points along the route of its patrol, or the end of its way.
    [[nodiscard]] std::vector<glm::vec2> CollectPost(const EnemyPlace& enemy);

    // The point of a line that is the nearest one to the place. A line may also be a single point.
    [[nodiscard]] glm::vec2 FindNearestPoint(std::span<const glm::vec2> line, glm::vec2 place);
}
