#include "Gameplay/AimAssist.h"

#include "Core/Math/Angle.h"
#include "Gameplay/Enemy.h"
#include "World/Components.h"
#include "World/SceneObjects.h"

#include <glm/geometric.hpp>
#include <glm/trigonometric.hpp>

#include <algorithm>
#include <cmath>
#include <vector>

namespace SmallCaliber::Gameplay
{
    namespace
    {
        struct Target
        {
            float turn = 0.0f; // From the direction of the stick, in radians
            float distance = 0.0f;
        };

        // Every enemy that can be hit. Of those in nearly the same direction only the nearest one counts: it stands in front
        // of the others, and between two so close together the aim would jump.
        std::vector<Target> FindTargets(const entt::registry& registry, const Physics::PhysicsWorld& physics,
                                        const glm::vec3& position, float heading, float longestWay, float interpolationFactor)
        {
            constexpr float SameDirection = glm::radians(4.0f);

            std::vector<Target> targets;
            for (const auto [tank, enemy] : registry.view<const Enemy>().each())
            {
                const glm::vec3 place = World::InterpolatePlacement(registry, tank, interpolationFactor).position;
                const glm::vec3 way(place.x - position.x, 0.0f, place.z - position.z);
                const float distance = glm::length(way);
                if (distance < longestWay && physics.IsSightFree(position, place))
                    targets.push_back(
                        Target{.turn = Core::CalculateTurn(heading, std::atan2(-way.x, -way.z)), .distance = distance});
            }

            std::ranges::sort(targets, {}, &Target::distance);
            std::vector<Target> nearestTargets;
            for (const Target& target : targets)
                if (std::ranges::none_of(nearestTargets, [&](const Target& nearer)
                                         { return std::abs(Core::CalculateTurn(nearer.turn, target.turn)) < SameDirection; }))
                    nearestTargets.push_back(target);

            return nearestTargets;
        }
    }

    glm::vec3 AssistAim(const entt::registry& registry, const Physics::PhysicsWorld& physics, entt::entity tank,
                        const glm::vec3& direction, float longestWay, float interpolationFactor)
    {
        constexpr float Reach = glm::radians(5.0f); // To both sides
        constexpr float Strength = 0.8f;            // At 1 the aim would stand still on the enemy
        constexpr float FadingWay = 2.0f;           // Before the longest way, in meters

        const glm::vec3 position = World::InterpolatePlacement(registry, tank, interpolationFactor).position;
        const float heading = std::atan2(-direction.x, -direction.z);
        const std::vector<Target> targets = FindTargets(registry, physics, position, heading, longestWay, interpolationFactor);
        const auto nearest = std::ranges::min_element(targets, {}, [](const Target& target) { return std::abs(target.turn); });
        if (nearest == targets.end())
            return direction;

        // Between two enemies each one has its own half, so the aim does not jump from one to the other.
        float reach = Reach;
        for (const Target& target : targets)
            if (&target != &*nearest)
                reach = std::min(reach, std::abs(Core::CalculateTurn(nearest->turn, target.turn)) * 0.5f);

        const float share = std::abs(nearest->turn) / reach;
        if (share >= 1.0f)
            return direction;

        // The square is flat at the enemy, where the aim gets slow, and fits to the rest at the edge.
        const float strength = Strength * std::min((longestWay - nearest->distance) / FadingWay, 1.0f);
        const float turn = nearest->turn * strength * (1.0f - share);

        return glm::vec3(-std::sin(heading + turn), 0.0f, -std::cos(heading + turn));
    }
}
