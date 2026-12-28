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

    void CollectSceneObjects(const entt::registry& registry, float interpolationFactor, Renderer::Scene& scene)
    {
        constexpr glm::vec3 VerticalAxis(0.0f, 1.0f, 0.0f);

        scene.objects.clear();
        scene.nodeTransforms.clear();
        for (const entt::entity entity : registry.view<const Placement, const Appearance>(entt::exclude<Hidden>))
        {
            const Placement placement = InterpolatePlacement(registry, entity, interpolationFactor);
            const Appearance& appearance = registry.get<Appearance>(entity);

            const glm::mat4 placed = glm::translate(glm::mat4(1.0f), placement.position);
            const glm::mat4 turned = glm::rotate(placed, placement.heading, VerticalAxis);

            std::optional<std::size_t> firstNodeTransform;
            if (const Pose* pose = registry.try_get<Pose>(entity); pose != nullptr)
            {
                firstNodeTransform = scene.nodeTransforms.size();
                scene.nodeTransforms.append_range(pose->nodeTransforms);
            }

            const Transparency* found = registry.try_get<Transparency>(entity);
            const Transparency transparency = found != nullptr ? *found : Transparency{};

            scene.objects.push_back(Renderer::SceneObject{
                .model = appearance.model,
                .id = entt::to_integral(entity),
                .transform = glm::scale(turned, placement.scale),
                .paintColor = appearance.paintColor,
                .isThrowingShadow = appearance.isThrowingShadow,
                .opacity = transparency.opacity,
                .firstTransparentNode = transparency.firstNode,
                .windBend = appearance.windBend,
                .firstNodeTransform = firstNodeTransform,
            });
        }
    }
}
