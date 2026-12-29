#pragma once

#include "Gameplay/Level.h"
#include "Gameplay/Props.h"
#include "Physics/PhysicsWorld.h"
#include "Renderer/RenderSystem.h"
#include "World/GroundMap.h"
#include "World/LevelCamera.h"

#include <entt/entity/registry.hpp>

#include <expected>
#include <span>
#include <string>
#include <vector>

namespace SmallCaliber::Gameplay
{
    // The smallest rectangle around the origin that contains the whole border.
    [[nodiscard]] World::LevelSize CalculateLevelSize(const Level& level);

    // All props of a level: the ones of its list, the sections of its fences and the small stones along its water. Without the
    // rocks of its groves.
    [[nodiscard]] std::vector<PropPlace> CollectProps(const Level& level);

    // What covers the ground. The props are those of the function above: water flows around the rocks and under the bridges.
    // The map is larger than the level, because the camera looks over the border.
    [[nodiscard]] World::GroundMap CreateGroundMap(const Level& level, std::span<const PropPlace> props);

    // Fills the registry and the physics with everything of the level except the tanks, and brings its models to the renderer.
    // Returns what covers the ground.
    [[nodiscard]] std::expected<World::GroundMap, std::string> BuildLevel(const Level& level, entt::registry& registry,
                                                                          Physics::PhysicsWorld& physics,
                                                                          Renderer::RenderSystem& renderSystem);
}
