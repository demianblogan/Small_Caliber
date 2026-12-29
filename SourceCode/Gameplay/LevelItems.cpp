#include "Gameplay/LevelItems.h"

#include "Core/Math/Angle.h"
#include "Gameplay/TankTurret.h"

#include <glm/common.hpp>
#include <glm/geometric.hpp>
#include <glm/trigonometric.hpp>

#include <algorithm>
#include <cmath>
#include <limits>
#include <utility>

namespace SmallCaliber::Gameplay
{
    namespace
    {
        glm::vec3 TurnAroundVertical(const glm::vec3& way, float heading)
        {
            const glm::vec2 turned = Core::TurnOnGround(glm::vec2(way.x, way.z), heading);

            return glm::vec3(turned.x, way.y, turned.y);
        }

        // How far from the middle of the box the ray goes through it, as a part of its size. Nothing if it misses the box.
        std::optional<float> HitBox(const glm::vec3& origin, const glm::vec3& direction, const glm::vec3& middle,
                                    const glm::vec3& halfSize)
        {
            // Now the box is a cube around the origin that reaches from -1 to 1.
            const glm::vec3 start = (origin - middle) / halfSize;
            const glm::vec3 way = direction / halfSize;

            float entry = 0.0f;
            float exit = std::numeric_limits<float>::max();
            for (int axis = 0; axis < 3; ++axis)
            {
                constexpr float Parallel = 1.0e-6f;
                if (std::abs(way[axis]) < Parallel)
                {
                    if (std::abs(start[axis]) > 1.0f)
                        return std::nullopt;

                    continue;
                }

                const float first = (-1.0f - start[axis]) / way[axis];
                const float second = (1.0f - start[axis]) / way[axis];
                entry = std::max(entry, std::min(first, second));
                exit = std::min(exit, std::max(first, second));
            }
            if (entry > exit)
                return std::nullopt;

            return glm::length(start - way * (glm::dot(start, way) / glm::dot(way, way)));
        }
    }

    ItemPlace GetItemPlace(const Level& level, const LevelItem& item)
    {
        const auto convert = [](const auto& thing) { return ItemPlace{glm::vec2(thing.x, thing.z), thing.headingInDegrees}; };
        const auto convertScaled = [](const auto& thing)
        { return ItemPlace{glm::vec2(thing.x, thing.z), thing.headingInDegrees, thing.scale}; };

        switch (item.kind)
        {
            case LevelItem::Kind::Player:
                return ItemPlace{level.playerPlace, level.playerHeadingInDegrees};
            case LevelItem::Kind::Enemy:
                return ItemPlace{level.enemies[item.index].place, level.enemies[item.index].headingInDegrees};
            case LevelItem::Kind::Plant:
                return convertScaled(level.plants[item.index]);
            case LevelItem::Kind::Prop:
                return convertScaled(level.props[item.index]);
            case LevelItem::Kind::Fence:
                return convert(level.fences[item.index]);
            case LevelItem::Kind::Grove:
                return ItemPlace{level.groves[item.index].place, level.groves[item.index].headingInDegrees};
            case LevelItem::Kind::Block:
                return convert(level.blocks[item.index]);
        }

        std::unreachable();
    }

    std::optional<LevelItem> FindItemOnRay(const entt::registry& registry, const glm::vec3& origin, const glm::vec3& direction)
    {
        constexpr float MinHalfSize = 0.3f; // In meters: a post is hard to hit otherwise

        std::optional<LevelItem> found;
        float shortest = std::numeric_limits<float>::max();
        for (const auto [entity, part, placement] : registry.view<const ItemPart, const World::Placement>().each())
        {
            const glm::vec3 middle = (part.bounds.lowest + part.bounds.highest) * 0.5f * placement.scale;
            const glm::vec3 halfSize = (part.bounds.highest - part.bounds.lowest) * 0.5f * placement.scale;
            const std::optional<float> distance =
                HitBox(TurnAroundVertical(origin - placement.position, -placement.heading),
                       TurnAroundVertical(direction, -placement.heading), middle, glm::max(halfSize, glm::vec3(MinHalfSize)));
            if (distance.has_value() && *distance < shortest)
            {
                shortest = *distance;
                found = part.item;
            }
        }

        return found;
    }

    std::vector<std::array<glm::vec3, 4>> FindItemOutlines(const entt::registry& registry, const LevelItem& item)
    {
        std::vector<std::array<glm::vec3, 4>> outlines;
        for (const auto [entity, part, placement] : registry.view<const ItemPart, const World::Placement>().each())
        {
            if (part.item != item)
                continue;

            const auto findCorner = [&](float x, float z)
            {
                const glm::vec3 corner =
                    placement.position + TurnAroundVertical(glm::vec3(x, 0.0f, z) * placement.scale, placement.heading);

                return glm::vec3(corner.x, 0.0f, corner.z);
            };
            const glm::vec3& lowest = part.bounds.lowest;
            const glm::vec3& highest = part.bounds.highest;
            outlines.push_back({findCorner(lowest.x, lowest.z), findCorner(highest.x, lowest.z),
                                findCorner(highest.x, highest.z), findCorner(lowest.x, highest.z)});
        }

        return outlines;
    }

    void ShowItemAt(entt::registry& registry, const LevelItem& item, const ItemPlace& builtPlace, const ItemPlace& shownPlace)
    {
        const float turn = glm::radians(shownPlace.headingInDegrees - builtPlace.headingInDegrees);
        const float growth = shownPlace.scale / builtPlace.scale;
        for (const auto [entity, part, placement] : registry.view<const ItemPart, World::Placement>().each())
        {
            if (part.item != item)
                continue;

            const glm::vec2 way = glm::vec2(part.start.position.x, part.start.position.z) - builtPlace.place;
            const glm::vec2 place = shownPlace.place + Core::TurnOnGround(way, turn);
            placement = World::Placement{
                .position = glm::vec3(place.x, part.start.position.y, place.y),
                .heading = part.start.heading + turn,
                .scale = part.start.scale * growth,
            };

            // Of a tank. It must not be drawn between two places.
            if (World::PreviousPlacement* const previous = registry.try_get<World::PreviousPlacement>(entity);
                previous != nullptr)
                *previous = World::PreviousPlacement{.position = placement.position, .heading = placement.heading};
            if (registry.all_of<TankTurret>(entity))
                registry.replace<TankTurret>(entity,
                                             TankTurret{.heading = placement.heading, .previousHeading = placement.heading});
        }
    }
}
