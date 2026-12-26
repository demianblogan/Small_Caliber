#pragma once

#include "Physics/PhysicsWorld.h"
#include "Renderer/RenderSystem.h"
#include "Renderer/SceneLight.h"
#include "World/LevelCamera.h"

#include <entt/entity/registry.hpp>

#include <expected>
#include <string>

namespace SmallCaliber::Gameplay
{
    // About 2.5 x 2 screens.
    constexpr World::LevelSize TestGroundSize{.width = 116.0f, .depth = 60.0f};

    // A sunny day with a few clouds.
    constexpr Renderer::SceneLight TestGroundLight{
        .sun = {.heightInDegrees = 59.0f, .headingInDegrees = 128.0f, .color = {1.0f, 0.914f, 0.786f}, .brightness = 3.5f},
        .sky = {.zenithColor = {0.195f, 0.275f, 0.43f},
                .horizonColor = {0.42f, 0.47f, 0.52f},
                .groundColor = {0.08f, 0.10f, 0.04f},
                .brightness = 1.0f},
        .clouds = {.shadowStrength = 50},
    };

    // Fills the registry and the physics with a level for trying things out: ground with squares, on which speed can be seen,
    // and blocks as obstacles. Later, levels come from files.
    [[nodiscard]] std::expected<void, std::string> CreateTestGround(entt::registry& registry, Physics::PhysicsWorld& physics,
                                                                    Renderer::RenderSystem& renderSystem);
}
