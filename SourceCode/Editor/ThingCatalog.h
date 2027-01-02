#pragma once

#include "Gameplay/Level.h"
#include "Gameplay/LevelItems.h"

#include <glm/vec2.hpp>

#include <optional>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

namespace SmallCaliber::Editor
{
    // Something that the designer can place: a single thing, or a set of plants that grow together as a grove. A prop may be
    // the section of a fence, which comes in rows.
    using ThingKind = std::variant<Gameplay::PlantKind, Gameplay::PropKind, Gameplay::EnemyKind, Gameplay::GroveKind>;

    // The groups say what a thing is and not where it is used: a barrel stands in a camp, in a town and in a desert.
    struct ThingGroup
    {
        std::string_view name;
        std::vector<ThingKind> kinds;
    };

    // Everything that can be placed. The posts of fences are not there: every fence has its own.
    [[nodiscard]] const std::vector<ThingGroup>& GetThingGroups();

    // As in the file of the level.
    [[nodiscard]] std::string_view GetThingName(const ThingKind& kind) noexcept;

    // For people: "Dog rose" for "DogRose".
    [[nodiscard]] std::string CreateShownName(std::string_view name);

    [[nodiscard]] bool IsFence(const ThingKind& kind) noexcept;
    [[nodiscard]] bool IsBridge(const ThingKind& kind) noexcept;

    // Tanks and bridges have only one size. The size of fences and groves is no factor.
    [[nodiscard]] bool HasSizes(const ThingKind& kind) noexcept;

    // Plants, rocks and what else grows: no two of them should look the same.
    [[nodiscard]] bool IsNatural(const ThingKind& kind) noexcept;

    // Both return a level that its file can hold. A fence begins at the place and gets one section, a grove is
    // small and round.
    [[nodiscard]] Gameplay::Level AddThing(const Gameplay::Level& level, const ThingKind& kind,
                                           const Gameplay::ItemPlace& place);

    // A row that would begin where another one begins is turned around: every section brings its first post along, and two of
    // them would stand in each other.
    [[nodiscard]] Gameplay::Level AddFence(const Gameplay::Level& level, const Gameplay::FenceRow& row);

    // A row from the start in the direction of the end, with as many whole sections as fit best, at least one. With a step
    // its angle is a multiple of it, in degrees.
    [[nodiscard]] Gameplay::FenceRow CreateFenceRow(Gameplay::PropKind section, glm::vec2 start, glm::vec2 end,
                                                    std::optional<float> angleStep);

    // The same row from its last post to the first one.
    [[nodiscard]] Gameplay::FenceRow TurnAround(const Gameplay::FenceRow& row);

    // Where the last post stands.
    [[nodiscard]] glm::vec2 FindFenceEnd(const Gameplay::FenceRow& row);

    // The closest first or last post of a fence that is not farther away than the reach, in meters.
    [[nodiscard]] std::optional<glm::vec2> FindFencePost(const Gameplay::Level& level, glm::vec2 place, float reach);
}
