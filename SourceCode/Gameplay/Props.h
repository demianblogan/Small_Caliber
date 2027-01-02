#pragma once

#include "Gameplay/Breakables.h"
#include "Physics/PhysicsWorld.h"
#include "Renderer/ModelData.h"
#include "Renderer/RenderSystem.h"
#include "Renderer/Scene.h"
#include "World/GroundMap.h"

#include <entt/entity/registry.hpp>
#include <glm/vec2.hpp>

#include <array>
#include <expected>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace SmallCaliber::Gameplay
{
    // Things that people or time have left on a level.
    enum class PropKind
    {
        // Rocks: a tank has to drive around them.
        Boulder,
        FlatBoulder,

        // Fences are put together from sections. A section has a post at its left end; a single post closes the row.
        RailFence,
        RailFencePost,
        PicketFence,
        PicketFencePost,

        // A clearing in the forest
        LogPile,
        ThickLogs,
        Stump,
        StumpWithAxe,

        // A camp of soldiers
        SandbagWall,
        SandbagArc,
        RidgeTent,
        ArmyTent,
        Crate,
        Barrel,
        BlueBarrel,
        Campfire,

        // Meadows and roads
        HayBale,
        Signpost,

        // Leads across a river. A tank drives over it, and only the railings stop it.
        WoodenBridge,

        // A pasture and the forest around it
        HayCart,
        Reeds, // Also in shallow water
        FallenTrunk,
        Mushrooms,

        // More for a camp of soldiers
        AmmoBoxes,
        RadioTable,
        CamouflageNet,
        Lookout,

        // Has come down for the player.
        SupplyCrate,

        // A sawmill
        SawShed,
        SawBench,
        PlankStack,
        LogCart,
    };

    // In the order of PropKind: the names of the files in Assets/Models.
    inline constexpr std::array<std::string_view, 34> PropNames{
        "Boulder",   "FlatBoulder", "RailFence",    "RailFencePost", "PicketFence", "PicketFencePost", "LogPile",
        "ThickLogs", "Stump",       "StumpWithAxe", "SandbagWall",   "SandbagArc",  "RidgeTent",       "ArmyTent",
        "Crate",     "Barrel",      "BlueBarrel",   "Campfire",      "HayBale",     "Signpost",        "WoodenBridge",
        "HayCart",   "Reeds",       "FallenTrunk",  "Mushrooms",     "AmmoBoxes",   "RadioTable",      "CamouflageNet",
        "Lookout",   "SupplyCrate", "SawShed",      "SawBench",      "PlankStack",  "LogCart"};

    // Found by the number of the kind.
    struct PropModels
    {
        std::array<Renderer::Bounds, PropNames.size()> bounds;
        std::array<Renderer::ModelHandle, PropNames.size()> handles;
        std::array<std::vector<BreakablePart>, PropNames.size()> breakableParts; // Empty for a thing that stays whole
    };

    [[nodiscard]] std::expected<PropModels, std::string> LoadProps(Renderer::RenderSystem& renderSystem);

    // A part of the place that a thing takes away from tanks: round or a rectangle. In meters, in the axes of the model.
    struct FootprintPart
    {
        glm::vec2 middle{0.0f}; // Along X and Z
        float radius = 0.0f;    // 0 for a rectangle
        glm::vec2 size{0.0f};
        float heading = 0.0f; // In radians
        float height = 0.0f;  // Up to where the thing is solid
    };

    // Empty for a thing that does not stop a tank.
    [[nodiscard]] std::span<const FootprintPart> GetFootprint(PropKind kind) noexcept;

    // Whether it stops tanks until shells have destroyed it.
    [[nodiscard]] bool IsBarrier(PropKind kind) noexcept;

    // One thing of a level.
    struct PropPlace
    {
        PropKind kind = PropKind::Boulder;
        float x = 0.0f;
        float z = 0.0f;
        float headingInDegrees = 0.0f;
        float scale = 1.0f;
    };

    // A straight row of sections.
    struct FenceRow
    {
        PropKind section = PropKind::RailFence;

        // Where the first post stands.
        float x = 0.0f;
        float z = 0.0f;

        float headingInDegrees = 0.0f; // At 0 the row leads to the right, counter-clockwise from there
        int sectionCount = 1;
    };

    constexpr float FenceSectionLength = 2.0f; // In meters, as in Tools/Props/MakeProps.py

    // Appends all sections, and the last post unless another fence has one there already.
    void AddFence(const FenceRow& row, std::vector<PropPlace>& places, bool hasLastPost = true);

    // A rock with a smaller scale is so low that a tank drives over it.
    constexpr float MinObstacleScale = 0.5f;

    // The footprint where it is in the level. Empty for a thing that does not stop a tank.
    [[nodiscard]] std::vector<FootprintPart> PlaceFootprint(const PropPlace& place);

    // Puts the way over the bridge into the map. The water flows around its piles.
    void AddBridge(const PropPlace& place, World::GroundMap& ground);

    // Things with a footprint become obstacles, light ones break, and barriers do both. All of them stand on the ground, also
    // in the bed of a brook, only a bridge begins at the height of the meadow. Returns one entity for every place, in the same
    // order.
    std::vector<entt::entity> AddProps(entt::registry& registry, Physics::PhysicsWorld& physics, const PropModels& models,
                                       std::span<const PropPlace> places, const World::GroundMap& ground);
}
