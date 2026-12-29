#pragma once

#include <entt/entity/registry.hpp>
#include <glm/vec2.hpp>

#include <vector>

namespace SmallCaliber::Gameplay
{
    // The rectangle of a tank on the ground, for things that a tank runs into but the physics does not know. Its own axes are
    // to the right and backwards.
    struct Hull
    {
        entt::entity tank = entt::null;
        glm::vec2 middle{0.0f};
        glm::vec2 right{1.0f, 0.0f};
        glm::vec2 backwards{0.0f, 1.0f};
        glm::vec2 halfSize{1.0f};
        glm::vec2 driveDirection{0.0f}; // Length 1
        glm::vec2 velocity{0.0f};       // In meters per second
        float lostSpeed = 0.0f;         // See TankDrive
    };

    [[nodiscard]] std::vector<Hull> CollectHulls(const entt::registry& registry);

    // From the edge of the hull to the point, negative inside.
    [[nodiscard]] float CalculateGap(const Hull& hull, const glm::vec2& point);

    // How fast the hull comes closer to a point outside of it, in meters per second. Below 0 it drives away.
    [[nodiscard]] float CalculateApproachSpeed(const Hull& hull, const glm::vec2& point);

    // How far a point inside of the hull is from its edge in this direction.
    [[nodiscard]] float CalculateWayOut(const Hull& hull, const glm::vec2& point, const glm::vec2& direction);

    // Away from the side that the thing touches. One near a corner falls more to the side.
    [[nodiscard]] glm::vec2 ChooseFallDirection(const Hull& hull, const glm::vec2& thing);
}
