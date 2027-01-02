#include "Editor/ThingCatalog.h"

#include "Core/Math/Angle.h"
#include "Editor/LevelChanges.h"

#include <glm/geometric.hpp>
#include <glm/trigonometric.hpp>

#include <algorithm>
#include <cmath>
#include <utility>

namespace SmallCaliber::Editor
{
    using Gameplay::EnemyKind;
    using Gameplay::FenceRow;
    using Gameplay::GroveKind;
    using Gameplay::ItemPlace;
    using Gameplay::Level;
    using Gameplay::LevelItem;
    using Gameplay::PlantKind;
    using Gameplay::PropKind;

    const std::vector<ThingGroup>& GetThingGroups()
    {
        static const std::vector<ThingGroup> Groups{
            {"Nature sets",
             {GroveKind::BirchGrove, GroveKind::FirForest, GroveKind::OldForest, GroveKind::Bushes, GroveKind::Rocks}},
            {"Trees and bushes",
             {PlantKind::Oak, PlantKind::Pine, PlantKind::Birch, PlantKind::Spruce, PlantKind::Hazel, PlantKind::DogRose,
              PlantKind::Juniper, PlantKind::Elder, PlantKind::Heather}},
            {"Other nature",
             {PropKind::Boulder, PropKind::FlatBoulder, PropKind::Stump, PropKind::StumpWithAxe, PropKind::FallenTrunk,
              PropKind::Mushrooms, PropKind::Reeds}},
            {"Buildings",
             {PropKind::ArmyTent, PropKind::RidgeTent, PropKind::CamouflageNet, PropKind::Lookout, PropKind::SawShed,
              PropKind::WoodenBridge}},
            {"Fences and walls", {PropKind::RailFence, PropKind::PicketFence, PropKind::SandbagWall, PropKind::SandbagArc}},
            {"Goods and tools",
             {PropKind::Crate, PropKind::Barrel, PropKind::BlueBarrel, PropKind::SupplyCrate, PropKind::AmmoBoxes,
              PropKind::RadioTable, PropKind::Campfire, PropKind::Signpost, PropKind::SawBench, PropKind::PlankStack,
              PropKind::LogPile, PropKind::ThickLogs, PropKind::LogCart, PropKind::HayBale, PropKind::HayCart}},
            {"Units", {EnemyKind::Scout, EnemyKind::Grunt}},
        };

        return Groups;
    }

    std::string_view GetThingName(const ThingKind& kind) noexcept
    {
        if (const PlantKind* const plant = std::get_if<PlantKind>(&kind); plant != nullptr)
            return Gameplay::PlantNames[std::to_underlying(*plant)];
        if (const PropKind* const prop = std::get_if<PropKind>(&kind); prop != nullptr)
            return Gameplay::PropNames[std::to_underlying(*prop)];

        if (const GroveKind* const grove = std::get_if<GroveKind>(&kind); grove != nullptr)
            return Gameplay::GroveNames[std::to_underlying(*grove)];

        return Gameplay::EnemyNames[std::to_underlying(*std::get_if<EnemyKind>(&kind))];
    }

    std::string CreateShownName(std::string_view name)
    {
        std::string shown;
        for (const char character : name)
        {
            const bool isLarge = character >= 'A' && character <= 'Z';
            if (isLarge && !shown.empty())
            {
                shown += ' ';
                shown += static_cast<char>(character - 'A' + 'a');
            }
            else
                shown += character;
        }

        return shown;
    }

    bool IsFence(const ThingKind& kind) noexcept
    {
        return kind == ThingKind(PropKind::RailFence) || kind == ThingKind(PropKind::PicketFence);
    }

    bool IsBridge(const ThingKind& kind) noexcept
    {
        return kind == ThingKind(PropKind::WoodenBridge);
    }

    bool HasSizes(const ThingKind& kind) noexcept
    {
        return !std::holds_alternative<EnemyKind>(kind) && !std::holds_alternative<GroveKind>(kind) && !IsFence(kind) &&
               !IsBridge(kind);
    }

    bool IsNatural(const ThingKind& kind) noexcept
    {
        return std::holds_alternative<PlantKind>(kind) || kind == ThingKind(PropKind::Boulder) ||
               kind == ThingKind(PropKind::FlatBoulder) || kind == ThingKind(PropKind::Stump) ||
               kind == ThingKind(PropKind::Reeds) || kind == ThingKind(PropKind::Mushrooms);
    }

    Level AddThing(const Level& level, const ThingKind& kind, const ItemPlace& place)
    {
        Level changed = level;
        LevelItem item;
        if (const PlantKind* const plant = std::get_if<PlantKind>(&kind); plant != nullptr)
        {
            item = LevelItem{LevelItem::Kind::Plant, changed.plants.size()};
            changed.plants.push_back(Gameplay::PlantPlace{.kind = *plant});
        }
        else if (const EnemyKind* const enemy = std::get_if<EnemyKind>(&kind); enemy != nullptr)
        {
            item = LevelItem{LevelItem::Kind::Enemy, changed.enemies.size()};
            changed.enemies.push_back(Gameplay::EnemyPlace{.kind = *enemy});
        }
        else if (const GroveKind* const grove = std::get_if<GroveKind>(&kind); grove != nullptr)
        {
            constexpr float Radius = 6.0f;

            item = LevelItem{LevelItem::Kind::Grove, changed.groves.size()};
            changed.groves.push_back(Gameplay::Grove{.kind = *grove, .radii = glm::vec2(Radius)});
        }
        else if (IsFence(kind))
        {
            item = LevelItem{LevelItem::Kind::Fence, changed.fences.size()};
            changed.fences.push_back(FenceRow{.section = std::get<PropKind>(kind)});
        }
        else
        {
            item = LevelItem{LevelItem::Kind::Prop, changed.props.size()};
            changed.props.push_back(Gameplay::PropPlace{.kind = std::get<PropKind>(kind)});
        }

        // The new thing comes from the origin, and a mission that is there must not go along with it.
        changed = SetItemPlace(changed, item, place);
        changed.missions = level.missions;

        return changed;
    }

    Level AddFence(const Level& level, const FenceRow& row)
    {
        constexpr float Reach = 0.05f; // In meters. Places are rounded

        const bool isFirstPostThere =
            std::ranges::any_of(level.fences, [&row](const FenceRow& other)
                                { return glm::distance(glm::vec2(other.x, other.z), glm::vec2(row.x, row.z)) < Reach; });
        const FenceRow added = isFirstPostThere ? TurnAround(row) : row;
        Level changed = level;
        changed.fences.push_back(added);

        // Rounds the numbers.
        return SetItemPlace(changed, LevelItem{LevelItem::Kind::Fence, changed.fences.size() - 1},
                            ItemPlace{.place = glm::vec2(added.x, added.z), .headingInDegrees = added.headingInDegrees});
    }

    FenceRow CreateFenceRow(PropKind section, glm::vec2 start, glm::vec2 end, std::optional<float> angleStep)
    {
        const glm::vec2 way = end - start;
        float heading = glm::degrees(std::atan2(-way.y, way.x));
        if (angleStep.has_value())
            heading = std::round(heading / *angleStep) * *angleStep;

        const auto count = static_cast<int>(std::lround(glm::length(way) / Gameplay::FenceSectionLength));

        return FenceRow{.section = section,
                        .x = start.x,
                        .z = start.y,
                        .headingInDegrees = heading,
                        .sectionCount = std::clamp(count, 1, Gameplay::MaxFenceSectionCount)};
    }

    FenceRow TurnAround(const FenceRow& row)
    {
        const glm::vec2 end = FindFenceEnd(row);
        FenceRow turned = row;
        turned.x = end.x;
        turned.z = end.y;
        turned.headingInDegrees += 180.0f;

        return turned;
    }

    glm::vec2 FindFenceEnd(const FenceRow& row)
    {
        const float length = static_cast<float>(row.sectionCount) * Gameplay::FenceSectionLength;

        return glm::vec2(row.x, row.z) + Core::TurnOnGround(glm::vec2(length, 0.0f), glm::radians(row.headingInDegrees));
    }

    std::optional<glm::vec2> FindFencePost(const Level& level, glm::vec2 place, float reach)
    {
        std::optional<glm::vec2> found;
        for (const FenceRow& row : level.fences)
            for (const glm::vec2 post : {glm::vec2(row.x, row.z), FindFenceEnd(row)})
                if (const float distance = glm::distance(post, place); distance <= reach)
                {
                    reach = distance;
                    found = post;
                }

        return found;
    }
}
