#pragma once

#include "Renderer/Scene.h"
#include "World/Components.h"

#include <entt/entity/registry.hpp>
#include <glm/mat4x4.hpp>

namespace SmallCaliber::World
{
    // Copies every Placement to the PreviousPlacement of the same entity. Called at the start of a tick, before anything
    // moves.
    void RememberPlacements(entt::registry& registry);

    // Where a thing with a Placement is drawn. The factor says how much of the time between the last two ticks has passed, see
    // Core::FixedTimestep.
    [[nodiscard]] Placement InterpolatePlacement(const entt::registry& registry, entt::entity entity,
                                                 float interpolationFactor);

    // How a thing leans at the same moment. Without a Stance it stands upright.
    [[nodiscard]] Lean InterpolateLean(const entt::registry& registry, entt::entity entity, float interpolationFactor);

    // Takes a point of a thing to its place in the world at that moment.
    [[nodiscard]] glm::mat4 CalculateTransform(const entt::registry& registry, entt::entity entity, float interpolationFactor);

    // Lists every entity that has a Placement and an Appearance, and its Pose. The old objects are replaced.
    void CollectSceneObjects(const entt::registry& registry, float interpolationFactor, Renderer::Scene& scene);
}
