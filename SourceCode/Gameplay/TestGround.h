#pragma once

#include "Gameplay/Plants.h"
#include "Gameplay/Props.h"
#include "Physics/PhysicsWorld.h"
#include "Renderer/RenderSystem.h"
#include "Renderer/SceneLight.h"
#include "World/GroundMap.h"
#include "World/LevelCamera.h"

#include <entt/entity/registry.hpp>
#include <glm/vec3.hpp>

#include <expected>
#include <span>
#include <string>
#include <vector>

namespace SmallCaliber::Gameplay
{
    // About 2.5 x 2 screens.
    constexpr World::LevelSize TestGroundSize{.width = 116.0f, .depth = 60.0f};

    // A sunny day with a few clouds.
    constexpr Renderer::SceneLight TestGroundLight{
        .sun = {.heightInDegrees = 45.0f, .headingInDegrees = 128.0f, .color = {1.0f, 0.914f, 0.786f}, .brightness = 4.2f},
        .sky = {.zenithColor = {0.195f, 0.275f, 0.43f},
                .horizonColor = {0.42f, 0.47f, 0.52f},
                .groundColor = {0.08f, 0.10f, 0.04f},
                .brightness = 1.0f},
        .clouds = {.shadowStrength = 30},
    };

    // An obstacle that stands on the ground.
    struct Block
    {
        float x = 0.0f;
        float z = 0.0f;
        glm::vec3 size{1.0f};
        float headingInDegrees = 0.0f;
        glm::vec3 color{1.0f}; // In linear numbers
    };

    // The usual ones: room to drive fast in the middle, narrow places at the sides, and turned walls to slide along.
    [[nodiscard]] std::span<const Block> GetTestGroundBlocks() noexcept;

    // Every kind of tree and bush, alone and in groups, away from the roads and the sand.
    [[nodiscard]] std::span<const PlantPlace> GetTestGroundPlants() noexcept;

    // Rocks, fences, and the camp and the clearing of level 1.
    [[nodiscard]] std::vector<PropPlace> GetTestGroundProps();

    // Fills the registry and the physics with a level for trying things out: a meadow with a dirt road, sand and the blocks.
    // If there are no blocks in its way, a brook crosses the road. Returns what covers the ground. Later, levels come from
    // files.
    [[nodiscard]] std::expected<World::GroundMap, std::string> CreateTestGround(entt::registry& registry,
                                                                                Physics::PhysicsWorld& physics,
                                                                                Renderer::RenderSystem& renderSystem,
                                                                                std::span<const Block> blocks, bool hasBrook);
}
