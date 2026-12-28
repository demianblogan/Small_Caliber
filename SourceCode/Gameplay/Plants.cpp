#include "Gameplay/Plants.h"

#include "Platform/ExecutableDirectory.h"
#include "Renderer/ModelData.h"
#include "World/Components.h"

#include <glm/trigonometric.hpp>
#include <glm/vec3.hpp>

#include <cstddef>
#include <format>
#include <utility>

namespace SmallCaliber::Gameplay
{
    std::expected<PlantModels, std::string> LoadPlants(Renderer::RenderSystem& renderSystem)
    {
        PlantModels models;
        for (std::size_t index = 0; index < PlantNames.size(); ++index)
        {
            std::expected<Renderer::ModelData, std::string> data = Renderer::LoadModel(
                Platform::GetExecutableDirectory() / "Assets" / "Models" / std::format("{}.glb", PlantNames[index]));
            if (!data.has_value())
                return std::unexpected(data.error());

            const std::expected<Renderer::ModelHandle, std::string> model =
                renderSystem.AddModel(std::move(*data), PlantNames[index]);
            if (!model.has_value())
                return std::unexpected(model.error());

            models[index] = *model;
        }

        return models;
    }

    void AddPlants(entt::registry& registry, const PlantModels& models, std::span<const PlantPlace> places)
    {
        for (const PlantPlace& place : places)
        {
            const entt::entity plant = registry.create();
            registry.emplace<World::Placement>(plant, World::Placement{
                                                          .position = glm::vec3(place.x, 0.0f, place.z),
                                                          .heading = glm::radians(place.headingInDegrees),
                                                          .scale = glm::vec3(place.scale),
                                                      });
            registry.emplace<World::Appearance>(plant, World::Appearance{.model = models[std::to_underlying(place.kind)]});
        }
    }
}
