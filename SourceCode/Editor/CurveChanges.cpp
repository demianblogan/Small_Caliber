#include "Editor/CurveChanges.h"

#include "Editor/LevelChanges.h"
#include "World/GroundMap.h"

#include <glm/geometric.hpp>

#include <algorithm>
#include <cassert>
#include <cstddef>
#include <format>
#include <iterator>
#include <limits>

namespace SmallCaliber::Editor
{
    using Gameplay::Level;
    using Gameplay::Road;
    using Gameplay::Stream;
    using Gameplay::StreamKind;

    namespace
    {
        Road CreateRoad(const Curve& curve)
        {
            return Road{.points = curve.points, .width = curve.width, .hasGrassStrip = curve.hasGrassStrip};
        }

        Stream CreateStream(const Curve& curve)
        {
            return Stream{.kind = curve.kind == CurveKind::Brook ? StreamKind::Brook : StreamKind::River,
                          .points = curve.points,
                          .width = curve.width,
                          .fords = curve.fords,
                          .hasEdgeStones = curve.hasEdgeStones};
        }

        // While a curve is drawn it may have only one point.
        void PutFordsOnCurve(Curve& curve)
        {
            if (curve.points.size() < 2)
                return;

            for (glm::vec2& ford : curve.fords)
                ford = RoundPlace(FindNearestPlace(curve.points, ford).place);
        }

        template <typename List>
        void Erase(List& list, std::size_t index)
        {
            assert(index < list.size());

            list.erase(list.begin() + static_cast<std::ptrdiff_t>(index));
        }
    }

    WidthLimits GetWidthLimits(CurveKind kind)
    {
        switch (kind)
        {
            case CurveKind::Road:
                return WidthLimits{.min = 2.0f, .usual = 4.4f, .max = 20.0f};
            case CurveKind::Brook:
                return WidthLimits{.min = 1.5f, .usual = 3.5f, .max = 8.0f};
            case CurveKind::River:
                break;
        }

        return WidthLimits{.min = 4.0f, .usual = 7.0f, .max = 30.0f};
    }

    std::vector<CurveID> CollectCurves(const Level& level)
    {
        std::vector<CurveID> ids;
        for (std::size_t index = 0; index < level.roads.size(); ++index)
            ids.push_back(CurveID{.isRoad = true, .index = index});
        for (std::size_t index = 0; index < level.streams.size(); ++index)
            ids.push_back(CurveID{.isRoad = false, .index = index});

        return ids;
    }

    Curve GetCurve(const Level& level, CurveID id)
    {
        if (id.isRoad)
        {
            const Road& road = level.roads.at(id.index);

            return Curve{
                .kind = CurveKind::Road, .points = road.points, .width = road.width, .hasGrassStrip = road.hasGrassStrip};
        }

        const Stream& stream = level.streams.at(id.index);

        return Curve{.kind = stream.kind == StreamKind::Brook ? CurveKind::Brook : CurveKind::River,
                     .points = stream.points,
                     .width = stream.width,
                     .hasEdgeStones = stream.hasEdgeStones,
                     .fords = stream.fords};
    }

    ChangedCurve AddCurve(const Level& level, const Curve& curve)
    {
        ChangedCurve changed{.level = level, .id = {.isRoad = curve.kind == CurveKind::Road}};
        if (changed.id.isRoad)
        {
            changed.id.index = level.roads.size();
            changed.level.roads.push_back(CreateRoad(curve));
        }
        else
        {
            changed.id.index = level.streams.size();
            changed.level.streams.push_back(CreateStream(curve));
        }

        return changed;
    }

    ChangedCurve ReplaceCurve(const Level& level, CurveID id, const Curve& curve)
    {
        if (id.isRoad != (curve.kind == CurveKind::Road))
            return AddCurve(RemoveCurve(level, id), curve);

        ChangedCurve changed{.level = level, .id = id};
        if (id.isRoad)
            changed.level.roads.at(id.index) = CreateRoad(curve);
        else
            changed.level.streams.at(id.index) = CreateStream(curve);

        return changed;
    }

    Level RemoveCurve(const Level& level, CurveID id)
    {
        Level changed = level;
        if (id.isRoad)
            Erase(changed.roads, id.index);
        else
            Erase(changed.streams, id.index);

        return changed;
    }

    std::optional<std::string> FindCurveMistake(const Curve& curve)
    {
        constexpr float MinDistance = 1.0f; // In meters

        if (curve.points.size() < 2)
            return "two points are needed at least";
        for (std::size_t index = 0; index + 1 < curve.points.size(); ++index)
            if (glm::distance(curve.points[index], curve.points[index + 1]) < MinDistance)
                return std::format("two points are nearer to each other than {} m", MinDistance);

        return std::nullopt;
    }

    Curve ChangeKind(const Curve& curve, CurveKind kind)
    {
        Curve changed = curve;
        if (kind == curve.kind)
            return changed;

        changed.kind = kind;
        changed.width = GetWidthLimits(kind).usual;
        if (kind != CurveKind::Brook)
            changed.fords.clear();

        return changed;
    }

    Curve MovePoint(const Curve& curve, std::size_t point, glm::vec2 place)
    {
        Curve changed = curve;
        changed.points.at(point) = RoundPlace(place);
        PutFordsOnCurve(changed);

        return changed;
    }

    Curve MoveCurve(const Curve& curve, glm::vec2 shift)
    {
        Curve changed = curve;
        for (glm::vec2& point : changed.points)
            point = RoundPlace(point + shift);
        for (glm::vec2& ford : changed.fords)
            ford = RoundPlace(ford + shift);

        return changed;
    }

    Curve RemovePoint(const Curve& curve, std::size_t point)
    {
        Curve changed = curve;
        Erase(changed.points, point);
        PutFordsOnCurve(changed);

        return changed;
    }

    Curve TurnAround(const Curve& curve)
    {
        Curve changed = curve;
        std::ranges::reverse(changed.points);

        return changed;
    }

    NewPoint InsertPoint(const Curve& curve, glm::vec2 place)
    {
        const NearestPlace nearest = FindNearestPlace(curve.points, place);
        NewPoint added{.curve = curve, .point = nearest.part + 1};
        added.curve.points.insert(added.curve.points.begin() + static_cast<std::ptrdiff_t>(added.point),
                                  RoundPlace(nearest.place));
        PutFordsOnCurve(added.curve);

        return added;
    }

    NewPoint AppendPoint(const Curve& curve, glm::vec2 place)
    {
        assert(!curve.points.empty());

        const bool isAtStart =
            glm::distance(curve.points.front(), place) < glm::distance(curve.points.back(), place) && curve.points.size() > 1;
        NewPoint added{.curve = curve, .point = isAtStart ? 0 : curve.points.size()};
        added.curve.points.insert(added.curve.points.begin() + static_cast<std::ptrdiff_t>(added.point), RoundPlace(place));
        PutFordsOnCurve(added.curve);

        return added;
    }

    NearestPlace FindNearestPlace(std::span<const glm::vec2> points, glm::vec2 place)
    {
        assert(points.size() >= 2);

        const std::vector<glm::vec2> curve = World::CreateCurve(points);
        const std::size_t linesPerPart = (curve.size() - 1) / (points.size() - 1);

        NearestPlace nearest;
        float shortest = std::numeric_limits<float>::max();
        for (std::size_t index = 0; index + 1 < curve.size(); ++index)
        {
            const glm::vec2 line = curve[index + 1] - curve[index];
            const float squaredLength = std::max(glm::dot(line, line), 0.0001f);
            const float share = std::clamp(glm::dot(place - curve[index], line) / squaredLength, 0.0f, 1.0f);
            const glm::vec2 candidate = curve[index] + line * share;
            if (const float distance = glm::distance(candidate, place); distance < shortest)
            {
                shortest = distance;
                nearest = NearestPlace{.place = candidate, .part = index / linesPerPart};
            }
        }

        return nearest;
    }
}
