#pragma once

#include "Gameplay/Fences.h"
#include "Physics/PhysicsWorld.h"
#include "Renderer/RenderSystem.h"
#include "Renderer/Scene.h"

#include <entt/entity/registry.hpp>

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
    };

    // In the order of PropKind: the names of the files in Assets/Models.
    inline constexpr std::array<std::string_view, 6> PropNames{"Boulder",       "FlatBoulder", "RailFence",
                                                               "RailFencePost", "PicketFence", "PicketFencePost"};

    // Found by the number of the kind.
    struct PropModels
    {
        std::array<Renderer::ModelHandle, PropNames.size()> handles;
        std::array<std::vector<FencePieceShape>, PropNames.size()> fencePieces; // Empty for rocks
    };

    [[nodiscard]] std::expected<PropModels, std::string> LoadProps(Renderer::RenderSystem& renderSystem);

    // In meters. 0 for a thing that does not stop a tank.
    [[nodiscard]] float GetRockRadius(PropKind kind) noexcept;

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

    // Appends all sections and the last post.
    void AddFence(const FenceRow& row, std::vector<PropPlace>& places);

    // Rocks become obstacles, and fences get the parts into which they break.
    void AddProps(entt::registry& registry, Physics::PhysicsWorld& physics, const PropModels& models,
                  std::span<const PropPlace> places);
}
