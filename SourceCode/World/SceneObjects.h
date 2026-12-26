#pragma once

#include "Renderer/Scene.h"

#include <entt/entity/registry.hpp>

#include <vector>

namespace SmallCaliber::World
{
    // Copies every Placement to the PreviousPlacement of the same entity. Called at the start of a tick, before anything
    // moves.
    void RememberPlacements(entt::registry& registry);

    // Lists every entity that has a Placement and an Appearance. The old content of the list is replaced. The factor says how
    // much of the time between the last two ticks has passed, see Core::FixedTimestep.
    void CollectSceneObjects(const entt::registry& registry, float interpolationFactor,
                             std::vector<Renderer::SceneObject>& objects);
}
