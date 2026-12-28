#pragma once

#include "Renderer/RenderSystem.h"
#include "Renderer/Scene.h"

#include <entt/entity/registry.hpp>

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

    void AddPlants(entt::registry& registry, const PlantModels& models, std::span<const PlantPlace> places);
}
