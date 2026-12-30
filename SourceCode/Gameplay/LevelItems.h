#pragma once

#include "Gameplay/Level.h"
#include "Renderer/ModelData.h"
#include "World/Components.h"

#include <entt/entity/registry.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

#include <array>
#include <cstddef>
#include <optional>
#include <vector>

namespace SmallCaliber::Gameplay
{
    // One thing that the designer of a level has placed: a tree, but also a whole fence or a whole grove.
    struct LevelItem
    {
        enum class Kind
        {
            Player,
            Enemy,
            Plant,
            Prop,
            Fence,
            Grove,
            Block,
        };

        Kind kind = Kind::Player;
        std::size_t index = 0; // In the list of the Level. There is only one player

        [[nodiscard]] bool operator==(const LevelItem&) const = default;
    };

    struct ItemPlace
    {
        glm::vec2 place{0.0f}; // X and Z. Of a fence it is the first post
        float headingInDegrees = 0.0f;
        float scale = 1.0f; // Only of plants and props
    };

    [[nodiscard]] ItemPlace GetItemPlace(const Level& level, const LevelItem& item);

    // A component of everything that belongs to an item: a grove has many entities, a tree has one.
    struct ItemPart
    {
        LevelItem item;
        Renderer::Bounds bounds; // In the axes of the model
        World::Placement start;  // As the level was built
    };

    // Finds what lies under the mouse. The ray needs no length of 1. If it goes through several things, it is the one that is
    // hit closest to its middle: so a crate in front of a large tree can be reached, and the tree, too.
    [[nodiscard]] std::optional<LevelItem> FindItemOnRay(const entt::registry& registry, const glm::vec3& origin,
                                                         const glm::vec3& direction);

    // The corners of a rectangle on the ground around every part of the item, as it is shown now.
    [[nodiscard]] std::vector<std::array<glm::vec3, 4>> FindItemOutlines(const entt::registry& registry,
                                                                         const LevelItem& item);

    // Shows an item that the level was built with at one place at another one, without building the level again. Only for the
    // picture: the physics and the ground do not change.
    void ShowItemAt(entt::registry& registry, const LevelItem& item, const ItemPlace& builtPlace, const ItemPlace& shownPlace);
}
