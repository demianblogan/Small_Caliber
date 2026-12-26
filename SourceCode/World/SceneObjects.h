#pragma once

#include "Renderer/Scene.h"

#include <entt/entity/registry.hpp>

namespace SmallCaliber::World
{
    // Copies every Placement to the PreviousPlacement of the same entity. Called at the start of a tick, before anything
    // moves.
    void RememberPlacements(entt::registry& registry);

    // Lists every entity that has a Placement and an Appearance, and its Pose. The old objects are replaced. The factor says
    // how much of the time between the last two ticks has passed, see Core::FixedTimestep.
    void CollectSceneObjects(const entt::registry& registry, float interpolationFactor, Renderer::Scene& scene);
}
