#pragma once

#include "Gameplay/TumblingPiece.h"
#include "World/GroundMap.h"

#include <entt/entity/registry.hpp>
#include <glm/gtc/quaternion.hpp>
#include <glm/vec3.hpp>

#include <cstddef>
#include <vector>

namespace SmallCaliber::Gameplay
{
    // A part of a tank that has flown off. It lies where it has fallen, wherever the tank goes, and disappears with it.
    struct LoosePart
    {
        std::size_t node = 0;
        glm::vec3 middle{0.0f}; // Of the box, in the space of the node
        TumblingPiece motion;

        // One tick earlier.
        glm::vec3 previousPosition{0.0f};
        glm::quat previousRotation = glm::identity<glm::quat>();
    };

    // A component of a tank with a World::Pose and a TankRig.
    struct LooseParts
    {
        std::vector<LoosePart> parts;
    };

    // Tears a part off. The velocity is in meters per second, the spin as in TumblingPiece. Does nothing if the part is off
    // already.
    void TearOff(entt::registry& registry, entt::entity tank, std::size_t node, const glm::vec3& velocity,
                 const glm::vec3& spin);

    // One tick.
    void MoveLooseParts(entt::registry& registry, const World::GroundMap& ground, float seconds);

    // Puts them into the pose of their tank. Called after the tanks were posed.
    void PoseLooseParts(entt::registry& registry, float interpolationFactor);
}
