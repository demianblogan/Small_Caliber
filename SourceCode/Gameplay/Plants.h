#pragma once

#include "Physics/PhysicsWorld.h"
#include "Renderer/RenderSystem.h"
#include "Renderer/Scene.h"

#include <entt/entity/registry.hpp>
#include <glm/vec3.hpp>

#include <array>
#include <expected>
#include <span>
#include <string>
#include <string_view>

namespace SmallCaliber::Gameplay
{
    enum class PlantKind
    {
        // Big trees
        Oak,
        Pine,

        // Small trees
        Birch,
        Spruce,

        // Bushes
        Hazel,
        DogRose,
        Juniper,
    };

    // What happens when a tank drives into the plant.
    enum class PlantSize
    {
        BigTree,   // Stops the tank
        SmallTree, // Falls
        Bush,      // Is crushed
    };

    // The measures of a plant, in meters. A bush has no trunk.
    struct PlantTraits
    {
        PlantSize size = PlantSize::Bush;
        float trunkRadius = 0.0f;
        float height = 1.0f;
        float crownRadius = 1.0f;
        float crownHeight = 0.5f;  // Of the middle of the crown
        glm::vec3 leafColor{1.0f}; // In linear numbers, the same as in the crown
        float leafRadius = 0.1f;   // Half of the length
        float windShift = 0.1f;    // How far a strong gust moves the top
    };

    [[nodiscard]] const PlantTraits& GetPlantTraits(PlantKind kind) noexcept;

    // In the order of PlantKind: the names of the files in Assets/Models.
    inline constexpr std::array<std::string_view, 7> PlantNames{"Oak",   "Pine",    "Birch",  "Spruce",
                                                                "Hazel", "DogRose", "Juniper"};

    // One plant of a level.
    struct PlantPlace
    {
        PlantKind kind = PlantKind::Oak;
        float x = 0.0f;
        float z = 0.0f;
        float headingInDegrees = 0.0f;
        float scale = 1.0f; // With different sizes and headings equal plants do not look the same
    };

    // Found by the number of the kind.
    using PlantModels = std::array<Renderer::ModelHandle, PlantNames.size()>;

    // Reads the models of all plants and brings them to the renderer.
    [[nodiscard]] std::expected<PlantModels, std::string> LoadPlants(Renderer::RenderSystem& renderSystem);

    // Big trees become obstacles. The plants get the component Plant, see PlantMotion.h.
    void AddPlants(entt::registry& registry, Physics::PhysicsWorld& physics, const PlantModels& models,
                   std::span<const PlantPlace> places);
}
