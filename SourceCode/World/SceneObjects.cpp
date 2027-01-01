#include "World/SceneObjects.h"

#include "Core/Math/Angle.h"

#include <glm/common.hpp>
#include <glm/ext/matrix_transform.hpp>

#include <cstddef>
#include <optional>

namespace SmallCaliber::World
{
    void RememberPlacements(entt::registry& registry)
    {
        for (const auto [entity, placement, previous] : registry.view<const Placement, PreviousPlacement>().each())
            previous = PreviousPlacement{.position = placement.position, .heading = placement.heading};
    }

    Placement InterpolatePlacement(const entt::registry& registry, entt::entity entity, float interpolationFactor)
    {
        Placement placement = registry.get<Placement>(entity);
        if (const PreviousPlacement* previous = registry.try_get<PreviousPlacement>(entity); previous != nullptr)
        {
            placement.position = glm::mix(previous->position, placement.position, interpolationFactor);
            placement.heading =
                previous->heading + Core::CalculateTurn(previous->heading, placement.heading) * interpolationFactor;
        }

        return placement;
    }

    Lean InterpolateLean(const entt::registry& registry, entt::entity entity, float interpolationFactor)
    {
        const Stance* stance = registry.try_get<Stance>(entity);
        if (stance == nullptr)
            return Lean{};

        return Lean{
            .height = glm::mix(stance->previousLean.height, stance->lean.height, interpolationFactor),
            .pitch = glm::mix(stance->previousLean.pitch, stance->lean.pitch, interpolationFactor),
            .roll = glm::mix(stance->previousLean.roll, stance->lean.roll, interpolationFactor),
        };
    }

    glm::mat4 CalculateTransform(const entt::registry& registry, entt::entity entity, float interpolationFactor)
    {
        constexpr glm::vec3 RightAxis(1.0f, 0.0f, 0.0f);
        constexpr glm::vec3 VerticalAxis(0.0f, 1.0f, 0.0f);
        constexpr glm::vec3 BackwardsAxis(0.0f, 0.0f, 1.0f);

        const Placement placement = InterpolatePlacement(registry, entity, interpolationFactor);

        // Most things only stand there.
        glm::mat4 transform(1.0f);
        if (registry.all_of<Stance>(entity))
        {
            const Lean lean = InterpolateLean(registry, entity, interpolationFactor);
            transform = glm::translate(transform, placement.position + glm::vec3(0.0f, lean.height, 0.0f));
            transform = glm::rotate(transform, placement.heading, VerticalAxis);
            transform = glm::rotate(glm::rotate(transform, lean.pitch, RightAxis), lean.roll, BackwardsAxis);
        }
        else
            transform = glm::rotate(glm::translate(transform, placement.position), placement.heading, VerticalAxis);

        return glm::scale(transform, placement.scale);
    }

    void CollectSceneObjects(const entt::registry& registry, float interpolationFactor, Renderer::Scene& scene)
    {
        scene.objects.clear();
        scene.nodeTransforms.clear();
        scene.hitMarks.clear();
        for (const entt::entity entity : registry.view<const Placement, const Appearance>(entt::exclude<Hidden>))
        {
            const Appearance& appearance = registry.get<Appearance>(entity);

            std::optional<std::size_t> firstNodeTransform;
            if (const Pose* pose = registry.try_get<Pose>(entity); pose != nullptr)
            {
                firstNodeTransform = scene.nodeTransforms.size();
                scene.nodeTransforms.append_range(pose->nodeTransforms);
            }

            const Transparency* found = registry.try_get<Transparency>(entity);
            const Transparency transparency = found != nullptr ? *found : Transparency{};

            const std::size_t firstHitMark = scene.hitMarks.size();
            if (const HitMarks* hitMarks = registry.try_get<HitMarks>(entity); hitMarks != nullptr)
                scene.hitMarks.append_range(hitMarks->marks);

            scene.objects.push_back(Renderer::SceneObject{
                .model = appearance.model,
                .id = entt::to_integral(entity),
                .transform = CalculateTransform(registry, entity, interpolationFactor),
                .paintColor = appearance.paintColor,
                .isThrowingShadow = appearance.isThrowingShadow,
                .opacity = transparency.opacity,
                .firstTransparentNode = transparency.firstNode,
                .windBend = appearance.windBend,
                .leafShift = appearance.leafShift,
                .firstLeafNode = appearance.firstLeafNode,
                .blastBend = appearance.blastBend,
                .windShare = appearance.windShare,
                .burn = appearance.burn,
                .firstHitMark = firstHitMark,
                .hitMarkCount = scene.hitMarks.size() - firstHitMark,
                .firstNodeTransform = firstNodeTransform,
            });
        }
    }
}
