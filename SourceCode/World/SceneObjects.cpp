#include "World/SceneObjects.h"

#include "World/Components.h"

#include <glm/ext/matrix_transform.hpp>

namespace SmallCaliber::World
{
    void CollectSceneObjects(const entt::registry& registry, std::vector<Renderer::SceneObject>& objects)
    {
        constexpr glm::vec3 VerticalAxis(0.0f, 1.0f, 0.0f);

        objects.clear();
        for (const auto [entity, placement, appearance] : registry.view<const Placement, const Appearance>().each())
        {
            const glm::mat4 placed = glm::translate(glm::mat4(1.0f), placement.position);
            const glm::mat4 turned = glm::rotate(placed, placement.heading, VerticalAxis);

            objects.push_back(Renderer::SceneObject{
                .model = appearance.model,
                .transform = glm::scale(turned, placement.scale),
                .paintColor = appearance.paintColor,
            });
        }
    }
}
