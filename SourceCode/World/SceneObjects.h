#pragma once

#include "Renderer/Scene.h"

#include <entt/entity/registry.hpp>

#include <vector>

namespace SmallCaliber::World
{
    // Lists every entity that has a Placement and an Appearance. The old content of the list is replaced.
    void CollectSceneObjects(const entt::registry& registry, std::vector<Renderer::SceneObject>& objects);
}
