#pragma once

#include "Gameplay/Level.h"
#include "Gameplay/LevelItems.h"

#include <glm/vec2.hpp>

#include <span>
#include <string_view>
#include <vector>

namespace SmallCaliber::Editor
{
    // What the designer does with some items at once. First they turn around the point, then they are shifted. Every item
    // grows where it stands.
    struct ItemChange
    {
        glm::vec2 middle{0.0f}; // X and Z of the point
        glm::vec2 shift{0.0f};
        float turnInDegrees = 0.0f; // Counter-clockwise from above
        float growth = 1.0f;
    };

    // To a centimeter, and not out of the largest level.
    [[nodiscard]] glm::vec2 RoundPlace(glm::vec2 place);

    // The items that stand in a list one after another, the player first.
    [[nodiscard]] std::vector<Gameplay::LevelItem> CollectItems(const Gameplay::Level& level);

    // "Oak" or "RailFence", as in the file of the level.
    [[nodiscard]] std::string_view GetItemName(const Gameplay::Level& level, const Gameplay::LevelItem& item);

    // Where the middle of the item is: of a fence it is not its place.
    [[nodiscard]] glm::vec2 FindItemMiddle(const Gameplay::Level& level, const Gameplay::LevelItem& item);

    // The mean of the middles. There must be at least one item.
    [[nodiscard]] glm::vec2 FindMiddle(const Gameplay::Level& level, std::span<const Gameplay::LevelItem> items);

    // Tanks and bridges have only one size.
    [[nodiscard]] bool CanGrow(const Gameplay::Level& level, const Gameplay::LevelItem& item);

    // All of these return a level that its file can hold: nothing leaves the limits of Level.h.
    [[nodiscard]] Gameplay::Level ChangeItems(const Gameplay::Level& level, std::span<const Gameplay::LevelItem> items,
                                              const ItemChange& change);
    [[nodiscard]] Gameplay::Level SetItemPlace(const Gameplay::Level& level, const Gameplay::LevelItem& item,
                                               const Gameplay::ItemPlace& place);

    // The player stays: a level needs exactly one.
    [[nodiscard]] Gameplay::Level DeleteItems(const Gameplay::Level& level, std::span<const Gameplay::LevelItem> items);

    struct CopiedItems
    {
        Gameplay::Level level;
        std::vector<Gameplay::LevelItem> copies;
    };

    // Puts things of another level there, also if they have been deleted from it since. The player is not copied.
    [[nodiscard]] CopiedItems PasteItems(const Gameplay::Level& level, const Gameplay::Level& source,
                                         std::span<const Gameplay::LevelItem> items, glm::vec2 shift);

    // The copies lie beside the originals.
    [[nodiscard]] CopiedItems CopyItems(const Gameplay::Level& level, std::span<const Gameplay::LevelItem> items,
                                        glm::vec2 shift);
}
