#include "Gameplay/Plants.h"

#include "Gameplay/GameSounds.h"
#include "Gameplay/PlantMotion.h"
#include "Gameplay/Solid.h"
#include "World/Components.h"

#include <glm/trigonometric.hpp>
#include <glm/vec3.hpp>

#include <utility>

namespace SmallCaliber::Gameplay
{
    namespace
    {
        // In the order of PlantKind. The models have these measures, see Tools/Plants/MakePlants.py.
        constexpr std::array<PlantTraits, PlantNames.size()> Traits{
            PlantTraits{PlantSize::BigTree, 0.50f, 5.8f, 3.1f, 3.4f, {0.048f, 0.145f, 0.029f}, 0.23f, 0.00f, 0.075f},
            PlantTraits{PlantSize::BigTree, 0.45f, 6.5f, 2.6f, 4.2f, {0.060f, 0.138f, 0.042f}, 0.21f, 0.00f, 0.075f},
            PlantTraits{PlantSize::SmallTree, 0.14f, 4.9f, 1.1f, 3.3f, {0.155f, 0.275f, 0.046f}, 0.15f, 0.12f, 0.075f},
            PlantTraits{PlantSize::SmallTree, 0.16f, 5.0f, 1.4f, 2.0f, {0.038f, 0.112f, 0.035f}, 0.18f, 0.14f, 0.075f},
            PlantTraits{PlantSize::Bush, 0.0f, 1.6f, 1.25f, 0.8f, {0.062f, 0.142f, 0.025f}, 0.19f, 0.15f, 0.041f},
            PlantTraits{PlantSize::Bush, 0.0f, 1.2f, 1.00f, 0.6f, {0.042f, 0.122f, 0.030f}, 0.14f, 0.11f, 0.041f},
            PlantTraits{PlantSize::Bush, 0.0f, 1.7f, 0.90f, 0.7f, {0.128f, 0.200f, 0.088f}, 0.12f, 0.10f, 0.041f},
            PlantTraits{PlantSize::Bush, 0.0f, 1.8f, 1.15f, 0.9f, {0.075f, 0.155f, 0.032f}, 0.19f, 0.15f, 0.041f},
            PlantTraits{PlantSize::Bush, 0.0f, 0.9f, 1.10f, 0.4f, {0.092f, 0.150f, 0.052f}, 0.10f, 0.06f, 0.035f},
        };
    }

    const PlantTraits& GetPlantTraits(PlantKind kind) noexcept
    {
        return Traits[std::to_underlying(kind)];
    }

    std::vector<entt::entity> AddPlants(entt::registry& registry, Physics::PhysicsWorld& physics, const PlantModels& models,
                                        std::span<const PlantPlace> places)
    {
        std::vector<entt::entity> plants;
        for (const PlantPlace& place : places)
        {
            const PlantTraits& traits = GetPlantTraits(place.kind);
            const entt::entity plant = plants.emplace_back(registry.create());
            registry.emplace<World::Placement>(plant, World::Placement{
                                                          .position = glm::vec3(place.x, 0.0f, place.z),
                                                          .heading = glm::radians(place.headingInDegrees),
                                                          .scale = glm::vec3(place.scale),
                                                      });
            registry.emplace<World::Appearance>(
                plant, World::Appearance{
                           .model = models[std::to_underlying(place.kind)],
                           .windBend = traits.windShift / (traits.height * traits.height * place.scale),
                           .leafShift = traits.leafShift,
                           .firstLeafNode = traits.size == PlantSize::Bush ? 0u : 1u,
                       });
            registry.emplace<World::Pose>(plant);
            Plant& added = registry.emplace<Plant>(plant, Plant{.kind = place.kind});
            registry.emplace<PlantSound>(plant);
            if (traits.size != PlantSize::Bush)
            {
                added.obstacle = physics.AddRoundObstacle(glm::vec3(place.x, 0.0f, place.z), traits.trunkRadius * place.scale);
                registry.emplace<Solid>(plant, Solid{.material = Material::Wood, .bodies = {*added.obstacle}});
            }

            // Through the crown of a big tree a tank is seen. The first node is the trunk. The other plants hide little, and
            // they fall when a tank drives into them.
            if (traits.size == PlantSize::BigTree)
                registry.emplace<World::Transparency>(plant, World::Transparency{.firstNode = 1});
        }

        return plants;
    }
}
