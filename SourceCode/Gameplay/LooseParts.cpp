#include "Gameplay/LooseParts.h"

#include "Gameplay/TankRig.h"
#include "World/Components.h"
#include "World/SceneObjects.h"

#include <glm/common.hpp>
#include <glm/ext/matrix_transform.hpp>
#include <glm/geometric.hpp>
#include <glm/mat3x3.hpp>
#include <glm/mat4x4.hpp>
#include <glm/matrix.hpp>
#include <glm/vec2.hpp>
#include <glm/vec4.hpp>

#include <algorithm>

namespace SmallCaliber::Gameplay
{
    void TearOff(entt::registry& registry, entt::entity tank, std::size_t node, const glm::vec3& velocity,
                 const glm::vec3& spin)
    {
        std::vector<LoosePart>& parts = registry.get_or_emplace<LooseParts>(tank).parts;
        if (std::ranges::contains(parts, node, &LoosePart::node))
            return;

        const TankShape& shape = *registry.get<TankRig>(tank).shape;
        const glm::mat4 transform = World::CalculateTransform(registry, tank, 1.0f) *
                                    CalculateNodeTransform(shape, registry.get<World::Pose>(tank).nodeTransforms, node);
        const Renderer::Bounds& bounds = shape.bounds[node];
        const glm::vec3 middle = (bounds.lowest + bounds.highest) * 0.5f;
        const glm::quat rotation = glm::normalize(glm::quat_cast(glm::mat3(transform)));
        const auto position = glm::vec3(transform * glm::vec4(middle, 1.0f));
        parts.push_back(LoosePart{
            .node = node,
            .middle = middle,
            .motion = {.halfSize = (bounds.highest - bounds.lowest) * 0.5f,
                       .position = position,
                       .rotation = rotation,
                       .velocity = velocity,
                       .spin = spin},
            .previousPosition = position,
            .previousRotation = rotation,
        });
    }

    void MoveLooseParts(entt::registry& registry, const World::GroundMap& ground, float seconds)
    {
        for (const auto [tank, loose] : registry.view<LooseParts>().each())
            for (LoosePart& part : loose.parts)
            {
                part.previousPosition = part.motion.position;
                part.previousRotation = part.motion.rotation;
                const float floor = ground.ReadDrivingHeight(glm::vec2(part.motion.position.x, part.motion.position.z));
                Tumble(part.motion, floor, seconds);
            }
    }

    void PoseLooseParts(entt::registry& registry, float interpolationFactor)
    {
        for (const auto [tank, loose, rig, pose] : registry.view<const LooseParts, const TankRig, World::Pose>().each())
        {
            const glm::mat4 transform = World::CalculateTransform(registry, tank, interpolationFactor);
            for (const LoosePart& part : loose.parts)
            {
                const glm::vec3 position = glm::mix(part.previousPosition, part.motion.position, interpolationFactor);
                const glm::quat rotation = glm::slerp(part.previousRotation, part.motion.rotation, interpolationFactor);
                const glm::mat4 place = glm::translate(glm::mat4(1.0f), position) * glm::mat4_cast(rotation) *
                                        glm::translate(glm::mat4(1.0f), -part.middle);

                glm::mat4 parent = transform;
                if (const std::optional<std::size_t> node = rig.shape->parents[part.node]; node.has_value())
                    parent = transform * CalculateNodeTransform(*rig.shape, pose.nodeTransforms, *node);
                pose.nodeTransforms[part.node] = glm::inverse(parent) * place;
            }
        }
    }
}
