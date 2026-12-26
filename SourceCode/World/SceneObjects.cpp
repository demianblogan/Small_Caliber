#include "World/SceneObjects.h"

#include "Core/Math/Angle.h"
#include "World/Components.h"

#include <glm/common.hpp>
#include <glm/ext/matrix_transform.hpp>

namespace SmallCaliber::World
{
    void RememberPlacements(entt::registry& registry)
    {
        for (const auto [entity, placement, previous] : registry.view<const Placement, PreviousPlacement>().each())
            previous = PreviousPlacement{.position = placement.position, .heading = placement.heading};
    }

    void CollectSceneObjects(const entt::registry& registry, float interpolationFactor,
                             std::vector<Renderer::SceneObject>& objects)
    {
        constexpr glm::vec3 VerticalAxis(0.0f, 1.0f, 0.0f);

        objects.clear();
        for (const auto [entity, placement, appearance] : registry.view<const Placement, const Appearance>().each())
        {
            glm::vec3 position = placement.position;
            float heading = placement.heading;
            if (const PreviousPlacement* previous = registry.try_get<PreviousPlacement>(entity); previous != nullptr)
            {
                position = glm::mix(previous->position, position, interpolationFactor);
                heading = previous->heading + Core::CalculateTurn(previous->heading, heading) * interpolationFactor;
            }

            const glm::mat4 placed = glm::translate(glm::mat4(1.0f), position);
            const glm::mat4 turned = glm::rotate(placed, heading, VerticalAxis);

            objects.push_back(Renderer::SceneObject{
                .model = appearance.model,
                .transform = glm::scale(turned, placement.scale),
                .paintColor = appearance.paintColor,
            });
        }
    }
}
