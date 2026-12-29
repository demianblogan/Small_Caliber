#include "Gameplay/TankHulls.h"

#include "Gameplay/TankDriving.h"
#include "Gameplay/TankRig.h"
#include "World/Components.h"

#include <glm/common.hpp>
#include <glm/geometric.hpp>

#include <algorithm>
#include <cmath>
#include <limits>

namespace SmallCaliber::Gameplay
{
    namespace
    {
        glm::vec2 ConvertToHull(const Hull& hull, const glm::vec2& direction)
        {
            return glm::vec2(glm::dot(direction, hull.right), glm::dot(direction, hull.backwards));
        }
    }

    std::vector<Hull> CollectHulls(const entt::registry& registry)
    {
        std::vector<Hull> hulls;
        for (const auto [entity, placement, rig, drive] :
             registry.view<const World::Placement, const TankRig, const TankDrive>().each())
        {
            const glm::vec2 backwards(std::sin(placement.heading), std::cos(placement.heading));
            hulls.push_back(Hull{
                .tank = entity,
                .middle = glm::vec2(placement.position.x, placement.position.z),
                .right = glm::vec2(backwards.y, -backwards.x),
                .backwards = backwards,
                .halfSize = rig.hullSize * 0.5f,
                .driveDirection = drive.isReversing ? backwards : -backwards,
                .velocity = -backwards * drive.speed,
                .lostSpeed = drive.lostSpeed,
            });
        }

        return hulls;
    }

    float CalculateGap(const Hull& hull, const glm::vec2& point)
    {
        const glm::vec2 outside = glm::abs(ConvertToHull(hull, point - hull.middle)) - hull.halfSize;

        return glm::length(glm::max(outside, glm::vec2(0.0f))) + std::min(std::max(outside.x, outside.y), 0.0f);
    }

    float CalculateApproachSpeed(const Hull& hull, const glm::vec2& point)
    {
        const glm::vec2 place = ConvertToHull(hull, point - hull.middle);
        const glm::vec2 way = place - glm::clamp(place, -hull.halfSize, hull.halfSize);
        const float distance = glm::length(way);

        // Inside there is no nearest side, and every movement goes against the point.
        return distance > 0.0f ? glm::dot(ConvertToHull(hull, hull.velocity), way) / distance : glm::length(hull.velocity);
    }

    float CalculateWayOut(const Hull& hull, const glm::vec2& point, const glm::vec2& direction)
    {
        const glm::vec2 place = ConvertToHull(hull, point - hull.middle);
        const glm::vec2 way = ConvertToHull(hull, direction);
        float shortest = std::numeric_limits<float>::max();
        for (int axis = 0; axis < 2; ++axis)
            if (std::abs(way[axis]) > 0.001f)
                shortest =
                    std::min(shortest, (hull.halfSize[axis] - place[axis] * glm::sign(way[axis])) / std::abs(way[axis]));

        return std::max(shortest, 0.0f);
    }

    glm::vec2 ChooseFallDirection(const Hull& hull, const glm::vec2& thing)
    {
        constexpr float SideShare = 0.45f;

        const glm::vec2 place = ConvertToHull(hull, thing - hull.middle) / hull.halfSize; // From -1 to 1
        const glm::vec2 direction = std::abs(place.y) > std::abs(place.x)
                                        ? hull.backwards * glm::sign(place.y) + hull.right * (place.x * SideShare)
                                        : hull.right * glm::sign(place.x) + hull.backwards * (place.y * SideShare);

        return glm::normalize(direction);
    }
}
