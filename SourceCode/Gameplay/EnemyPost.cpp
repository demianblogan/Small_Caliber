#include "Gameplay/EnemyPost.h"

#include <glm/common.hpp>
#include <glm/geometric.hpp>

#include <cassert>
#include <cstddef>

namespace SmallCaliber::Gameplay
{
    std::vector<glm::vec2> CollectPost(const EnemyPlace& enemy)
    {
        if (enemy.order == EnemyOrder::DriveTo)
            return {enemy.route.back()};

        std::vector<glm::vec2> line{enemy.place};
        if (enemy.order == EnemyOrder::Patrol)
        {
            line.insert(line.end(), enemy.route.begin(), enemy.route.end());
            if (enemy.isRouteClosed)
                line.push_back(enemy.place);
        }

        return line;
    }

    glm::vec2 FindNearestPoint(std::span<const glm::vec2> line, glm::vec2 place)
    {
        assert(!line.empty());

        glm::vec2 nearest = line.front();
        for (std::size_t index = 1; index < line.size(); ++index)
        {
            const glm::vec2 way = line[index] - line[index - 1];
            const float squaredLength = glm::dot(way, way);
            if (squaredLength == 0.0f)
                continue;

            const float share = glm::clamp(glm::dot(place - line[index - 1], way) / squaredLength, 0.0f, 1.0f);
            const glm::vec2 point = line[index - 1] + way * share;
            if (glm::distance(point, place) < glm::distance(nearest, place))
                nearest = point;
        }

        return nearest;
    }
}
