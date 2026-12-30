#include "Editor/GroveChanges.h"

#include "Gameplay/Groves.h"
#include "Gameplay/LevelBuilding.h"

#include <glm/common.hpp>
#include <glm/geometric.hpp>
#include <glm/trigonometric.hpp>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <vector>

namespace SmallCaliber::Editor
{
    using Gameplay::Grove;
    using Gameplay::GroveContents;
    using Gameplay::ItemPlace;
    using Gameplay::Level;
    using Gameplay::LevelItem;

    Grove CreateGroveStroke(glm::vec2 start, glm::vec2 end, float radius)
    {
        const glm::vec2 way = end - start;
        const float halfLength = glm::length(way) * 0.5f;

        return Grove{
            .place = (start + end) * 0.5f,
            .radii = glm::vec2(radius + halfLength, radius),
            .headingInDegrees = halfLength > 0.0f ? glm::degrees(std::atan2(-way.y, way.x)) : 0.0f,
        };
    }

    Level AddGrove(const Level& level, const Grove& grove)
    {
        constexpr float StepsPerMeter = 10.0f;

        Level changed = level;
        Grove& added = changed.groves.emplace_back(grove);
        added.radii = glm::clamp(glm::round(grove.radii * StepsPerMeter) / StepsPerMeter, Gameplay::MinEllipseRadius,
                                 Gameplay::MaxEllipseRadius);

        // Rounds the other numbers.
        return SetItemPlace(changed, LevelItem{LevelItem::Kind::Grove, changed.groves.size() - 1},
                            ItemPlace{.place = grove.place, .headingInDegrees = grove.headingInDegrees});
    }

    Level GrowNewGrove(const Level& level, const Grove& grove, const World::GroundMap& ground)
    {
        const Level changed = AddGrove(level, grove);
        const GroveContents contents = Gameplay::GrowGroves(changed, Gameplay::CollectProps(changed), ground);

        Level grown;
        const std::size_t added = level.groves.size();
        for (std::size_t index = 0; index < contents.plants.size(); ++index)
            if (contents.grovesOfPlants[index] == added)
                grown.plants.push_back(contents.plants[index]);
        for (std::size_t index = 0; index < contents.props.size(); ++index)
            if (contents.grovesOfProps[index] == added)
                grown.props.push_back(contents.props[index]);

        return grown;
    }

    CopiedItems TakeGrovesApart(const Level& level, std::span<const LevelItem> items, const World::GroundMap& ground)
    {
        std::vector<LevelItem> groves;
        CopiedItems result{.level = level, .copies = {}};
        for (const LevelItem& item : items)
            (item.kind == LevelItem::Kind::Grove ? groves : result.copies).push_back(item);

        const auto isTaken = [&groves](std::size_t grove)
        { return std::ranges::contains(groves, LevelItem{LevelItem::Kind::Grove, grove}); };
        const GroveContents contents = Gameplay::GrowGroves(level, Gameplay::CollectProps(level), ground);

        // The numbers in the file get as short as those of things placed by hand.
        const auto add = [&result](LevelItem::Kind kind, auto& list, const auto& thing)
        {
            list.push_back(thing);
            const LevelItem item{kind, list.size() - 1};
            result.copies.push_back(item);
            const ItemPlace place = Gameplay::GetItemPlace(result.level, item);
            result.level = SetItemPlace(result.level, item, place);
        };
        for (std::size_t index = 0; index < contents.plants.size(); ++index)
            if (isTaken(contents.grovesOfPlants[index]))
                add(LevelItem::Kind::Plant, result.level.plants, contents.plants[index]);
        for (std::size_t index = 0; index < contents.props.size(); ++index)
            if (isTaken(contents.grovesOfProps[index]))
                add(LevelItem::Kind::Prop, result.level.props, contents.props[index]);
        result.level = DeleteItems(result.level, groves);

        return result;
    }
}
