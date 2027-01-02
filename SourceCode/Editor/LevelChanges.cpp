#include "Editor/LevelChanges.h"

#include "Core/Math/Angle.h"
#include "Editor/MissionChanges.h"
#include "Gameplay/Plants.h"
#include "Gameplay/Props.h"

#include <glm/common.hpp>
#include <glm/trigonometric.hpp>
#include <glm/vec3.hpp>

#include <algorithm>
#include <cassert>
#include <cmath>
#include <cstddef>
#include <functional>
#include <type_traits>
#include <utility>

namespace SmallCaliber::Editor
{
    using Gameplay::ItemPlace;
    using Gameplay::Level;
    using Gameplay::LevelItem;

    namespace
    {
        // From 0 up to 360, to a tenth of a degree.
        float RoundHeading(float headingInDegrees)
        {
            constexpr float StepsPerDegree = 10.0f;
            const float rounded = std::round(headingInDegrees * StepsPerDegree) / StepsPerDegree;

            return rounded - std::floor(rounded / 360.0f) * 360.0f;
        }

        // To a percent.
        float RoundScale(float scale)
        {
            return std::clamp(std::round(scale * 100.0f) / 100.0f, Gameplay::MinThingScale, Gameplay::MaxThingScale);
        }

        // The place of a mission at a supply crate goes along with it.
        void MoveMissions(Level& level, const Gameplay::PropPlace& prop, glm::vec2 newPlace)
        {
            if (prop.kind != Gameplay::PropKind::SupplyCrate)
                return;

            for (Gameplay::Mission& mission : level.missions)
                if (mission.type == Gameplay::MissionType::ReachPlace && mission.place == glm::vec2(prop.x, prop.z))
                    mission.place = newPlace;
        }

        void SetPlace(Level& level, const LevelItem& item, const ItemPlace& newPlace)
        {
            const glm::vec2 place = RoundPlace(newPlace.place);
            const float heading = RoundHeading(newPlace.headingInDegrees);
            const auto set = [&](auto& thing)
            {
                thing.x = place.x;
                thing.z = place.y;
                thing.headingInDegrees = heading;
            };

            switch (item.kind)
            {
                case LevelItem::Kind::Player:
                    level.playerPlace = place;
                    level.playerHeadingInDegrees = heading;
                    break;
                case LevelItem::Kind::Enemy:
                    level.enemies[item.index].place = place;
                    level.enemies[item.index].headingInDegrees = heading;
                    break;
                case LevelItem::Kind::Plant:
                    set(level.plants[item.index]);
                    level.plants[item.index].scale = RoundScale(newPlace.scale);
                    break;
                case LevelItem::Kind::Prop:
                    MoveMissions(level, level.props[item.index], place);
                    set(level.props[item.index]);
                    if (CanGrow(level, item))
                        level.props[item.index].scale = RoundScale(newPlace.scale);
                    break;
                case LevelItem::Kind::Fence:
                    set(level.fences[item.index]);
                    break;
                case LevelItem::Kind::Grove:
                    level.groves[item.index].place = place;
                    level.groves[item.index].headingInDegrees = heading;
                    break;
                case LevelItem::Kind::Block:
                    set(level.blocks[item.index]);
                    break;
            }
        }

        // For the items whose size is not a part of ItemPlace.
        void Grow(Level& level, const LevelItem& item, float growth)
        {
            constexpr float StepsPerMeter = 10.0f;
            const auto grow = [growth](const auto& size) { return glm::round(size * growth * StepsPerMeter) / StepsPerMeter; };

            if (item.kind == LevelItem::Kind::Fence)
            {
                int& count = level.fences[item.index].sectionCount;
                count = std::clamp(static_cast<int>(std::lround(static_cast<float>(count) * growth)), 1,
                                   Gameplay::MaxFenceSectionCount);
            }
            else if (item.kind == LevelItem::Kind::Grove)
            {
                glm::vec2& radii = level.groves[item.index].radii;
                radii = glm::clamp(grow(radii), Gameplay::MinEllipseRadius, Gameplay::MaxEllipseRadius);
            }
            else if (item.kind == LevelItem::Kind::Block)
            {
                glm::vec3& size = level.blocks[item.index].size;
                size = glm::clamp(grow(size), Gameplay::MinBlockSize, Gameplay::MaxBlockSize);
            }
        }

        // The function gets the list of the kind. Nothing happens for the player, who has none.
        template <typename Function>
        void VisitList(Level& level, LevelItem::Kind kind, const Function& visit)
        {
            switch (kind)
            {
                case LevelItem::Kind::Player:
                    break;
                case LevelItem::Kind::Enemy:
                    visit(level.enemies);
                    break;
                case LevelItem::Kind::Plant:
                    visit(level.plants);
                    break;
                case LevelItem::Kind::Prop:
                    visit(level.props);
                    break;
                case LevelItem::Kind::Fence:
                    visit(level.fences);
                    break;
                case LevelItem::Kind::Grove:
                    visit(level.groves);
                    break;
                case LevelItem::Kind::Block:
                    visit(level.blocks);
                    break;
            }
        }
    }

    glm::vec2 RoundPlace(glm::vec2 place)
    {
        constexpr float StepsPerMeter = 100.0f;

        return glm::clamp(glm::round(place * StepsPerMeter) / StepsPerMeter, -Gameplay::MaxLevelReach,
                          Gameplay::MaxLevelReach);
    }

    std::vector<LevelItem> CollectItems(const Level& level)
    {
        using Kind = LevelItem::Kind;

        std::vector<LevelItem> items{LevelItem{Kind::Player}};
        const auto add = [&items](Kind kind, std::size_t count)
        {
            for (std::size_t index = 0; index < count; ++index)
                items.push_back(LevelItem{kind, index});
        };
        add(Kind::Enemy, level.enemies.size());
        add(Kind::Plant, level.plants.size());
        add(Kind::Prop, level.props.size());
        add(Kind::Fence, level.fences.size());
        add(Kind::Grove, level.groves.size());
        add(Kind::Block, level.blocks.size());

        return items;
    }

    std::string_view GetItemName(const Level& level, const LevelItem& item)
    {
        switch (item.kind)
        {
            case LevelItem::Kind::Player:
                return "Player";
            case LevelItem::Kind::Enemy:
                return Gameplay::EnemyNames[std::to_underlying(level.enemies[item.index].kind)];
            case LevelItem::Kind::Plant:
                return Gameplay::PlantNames[std::to_underlying(level.plants[item.index].kind)];
            case LevelItem::Kind::Prop:
                return Gameplay::PropNames[std::to_underlying(level.props[item.index].kind)];
            case LevelItem::Kind::Fence:
                return Gameplay::PropNames[std::to_underlying(level.fences[item.index].section)];
            case LevelItem::Kind::Grove:
                return Gameplay::GroveNames[std::to_underlying(level.groves[item.index].kind)];
            case LevelItem::Kind::Block:
                return "Block";
        }

        std::unreachable();
    }

    glm::vec2 FindItemMiddle(const Level& level, const LevelItem& item)
    {
        const ItemPlace place = Gameplay::GetItemPlace(level, item);
        if (item.kind != LevelItem::Kind::Fence)
            return place.place;

        const float length = static_cast<float>(level.fences[item.index].sectionCount) * Gameplay::FenceSectionLength;

        return place.place + Core::TurnOnGround(glm::vec2(length * 0.5f, 0.0f), glm::radians(place.headingInDegrees));
    }

    glm::vec2 FindMiddle(const Level& level, std::span<const LevelItem> items)
    {
        assert(!items.empty());

        glm::vec2 sum(0.0f);
        for (const LevelItem& item : items)
            sum += FindItemMiddle(level, item);

        return sum / static_cast<float>(items.size());
    }

    bool CanGrow(const Level& level, const LevelItem& item)
    {
        const bool isTank = item.kind == LevelItem::Kind::Player || item.kind == LevelItem::Kind::Enemy;
        const bool isBridge =
            item.kind == LevelItem::Kind::Prop && level.props[item.index].kind == Gameplay::PropKind::WoodenBridge;

        return !isTank && !isBridge;
    }

    Level ChangeItems(const Level& level, std::span<const LevelItem> items, const ItemChange& change)
    {
        Level changed = level;
        for (const LevelItem& item : items)
        {
            const ItemPlace place = Gameplay::GetItemPlace(level, item);
            SetPlace(changed, item,
                     ItemPlace{
                         .place = change.middle +
                                  Core::TurnOnGround(place.place - change.middle, glm::radians(change.turnInDegrees)) +
                                  change.shift,
                         .headingInDegrees = place.headingInDegrees + change.turnInDegrees,
                         .scale = place.scale * change.growth,
                     });
            if (change.growth != 1.0f)
                Grow(changed, item, change.growth);
        }

        return changed;
    }

    Level SetItemPlace(const Level& level, const LevelItem& item, const ItemPlace& place)
    {
        Level changed = level;
        SetPlace(changed, item, place);

        return changed;
    }

    Level DeleteItems(const Level& level, std::span<const LevelItem> items)
    {
        // From the last to the first, so that the numbers of the others stay right.
        std::vector<LevelItem> sorted(items.begin(), items.end());
        std::ranges::sort(sorted, std::ranges::greater{}, &LevelItem::index);

        Level changed = level;
        for (const LevelItem& item : sorted)
            VisitList(changed, item.kind,
                      [&item](auto& list) { list.erase(list.begin() + static_cast<std::ptrdiff_t>(item.index)); });
        TidyTargets(changed);

        return changed;
    }

    CopiedItems PasteItems(const Level& level, const Level& source, std::span<const LevelItem> items, glm::vec2 shift)
    {
        CopiedItems copied{.level = level, .copies = {}};
        Level originals = source; // It may be the same level, whose lists grow
        for (const LevelItem& item : items)
            VisitList(copied.level, item.kind,
                      [&](auto& list)
                      {
                          VisitList(originals, item.kind,
                                    [&](auto& originalList)
                                    {
                                        if constexpr (std::is_same_v<decltype(list), decltype(originalList)>)
                                            list.push_back(originalList[item.index]);
                                    });
                          copied.copies.push_back(LevelItem{item.kind, list.size() - 1});
                      });
        copied.level = ChangeItems(copied.level, copied.copies, ItemChange{.shift = shift});

        // The missions belong to the originals: they neither follow a copied crate nor mean a copied tank.
        copied.level.missions = level.missions;
        for (std::size_t index = level.enemies.size(); index < copied.level.enemies.size(); ++index)
            copied.level.enemies[index].id.reset();

        return copied;
    }

    CopiedItems CopyItems(const Level& level, std::span<const LevelItem> items, glm::vec2 shift)
    {
        return PasteItems(level, level, items, shift);
    }
}
