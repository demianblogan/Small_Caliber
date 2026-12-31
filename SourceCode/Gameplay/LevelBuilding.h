#pragma once

#include "Gameplay/Level.h"
#include "Gameplay/Plants.h"
#include "Gameplay/Props.h"
#include "Physics/PhysicsWorld.h"
#include "Renderer/RenderSystem.h"
#include "Renderer/Scene.h"
#include "World/GroundMap.h"
#include "World/LevelCamera.h"

#include <entt/entity/registry.hpp>
#include <glm/vec2.hpp>

#include <expected>
#include <optional>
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

    // Everything of the level that covers the ground, in its order, on an empty map or a part of it. The paint may be another
    // one than that of the level, or null.
    void PaintGround(const Level& level, const Renderer::ImageData* paint, std::span<const PropPlace> props,
                     World::GroundMap& map);

    // Paints a rectangle of the ground again, with other paint than the one of the level, and brings it to the renderer. The
    // map must be the one of this level. So a brush can be followed without building the whole level. The paint may be null.
    [[nodiscard]] std::expected<void, std::string> RepaintGround(const Level& level, const Renderer::ImageData* paint,
                                                                 glm::vec2 lowest, glm::vec2 highest, World::GroundMap& map,
                                                                 Renderer::RenderSystem& renderSystem);

    // The models that a level has needed so far. The renderer keeps them, so the level can be built again without loading.
    struct LevelModels
    {
        std::optional<PlantModels> plants;
        std::optional<PropModels> props;
        std::optional<Renderer::ModelHandle> block;
    };

    // Loads what is missing: for the editor, which can place everything.
    [[nodiscard]] std::expected<void, std::string> LoadAllModels(Renderer::RenderSystem& renderSystem, LevelModels& models);

    // Fills the registry and the physics with everything of the level except the tanks, and brings the ground and the missing
    // models to the renderer. Everything that the designer has placed gets the component ItemPart, and what is in the way of
    // tanks a DrivingObstacle. Returns what covers the ground.
    //
    // If a level is changed and built again, the ground that the renderer shows already saves loading the same textures. It
    // is a null pointer otherwise.
    [[nodiscard]] std::expected<World::GroundMap, std::string> BuildLevel(const Level& level, entt::registry& registry,
                                                                          Physics::PhysicsWorld& physics,
                                                                          Renderer::RenderSystem& renderSystem,
                                                                          LevelModels& models,
                                                                          const World::GroundMap* shownGround);
}
