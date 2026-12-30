#include "Editor/CurveChanges.h"

#include "Editor/LevelChanges.h"
#include "World/GroundMap.h"

#include <glm/geometric.hpp>
#include <glm/trigonometric.hpp>

#include <algorithm>
#include <cassert>
#include <cmath>
#include <cstddef>
#include <format>
#include <iterator>
#include <limits>
#include <utility>

namespace SmallCaliber::Editor
{
    using Gameplay::Level;
    using Gameplay::PropKind;
    using Gameplay::PropPlace;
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

        template <typename List>
        void Erase(List& list, std::size_t index)
        {
            assert(index < list.size());

            list.erase(list.begin() + static_cast<std::ptrdiff_t>(index));
        }

        // Of a direction on the ground, counter-clockwise from above. Up on the screen is -Z.
        float CalculateHeading(glm::vec2 direction)
        {
            return glm::degrees(std::atan2(-direction.y, direction.x));
        }

        // A bridge looks the same from both sides, so half a turn is enough.
        float RoundBridgeHeading(float headingInDegrees)
        {
            constexpr float StepsPerDegree = 10.0f;

            return std::round(std::remainder(headingInDegrees, 180.0f) * StepsPerDegree) / StepsPerDegree;
        }

        // The points have changed.
        void MoveCrossings(const Curve& before, Curve& curve)
        {
            if (before.points.size() < 2 || curve.points.size() < 2)
                return;

            for (glm::vec2& ford : curve.fords)
                ford = RoundPlace(FindNearestPlace(curve.points, ford).place);
            for (BridgePlace& bridge : curve.bridges)
            {
                const glm::vec2 oldDirection = FindNearestPlace(before.points, bridge.place).direction;
                const NearestPlace nearest = FindNearestPlace(curve.points, bridge.place);
                const float turn = CalculateHeading(nearest.direction) - CalculateHeading(oldDirection);
                bridge = BridgePlace{.place = RoundPlace(nearest.place),
                                     .headingInDegrees = RoundBridgeHeading(bridge.headingInDegrees + turn)};
            }
        }

        // Numbers of things: the bridges that lie on this stream and on no other one that is nearer.
        std::vector<std::size_t> FindBridges(const Level& level, std::size_t streamIndex)
        {
            std::vector<std::size_t> found;
            for (std::size_t index = 0; index < level.props.size(); ++index)
            {
                const PropPlace& prop = level.props[index];
                if (prop.kind != PropKind::WoodenBridge)
                    continue;

                const glm::vec2 place(prop.x, prop.z);
                const auto calculateDistance = [place](const Stream& stream)
                { return glm::distance(FindNearestPlace(stream.points, place).place, place); };
                const Stream& stream = level.streams.at(streamIndex);
                const float distance = calculateDistance(stream);
                const auto nearest = std::ranges::min_element(level.streams, {}, calculateDistance);
                if (distance <= stream.width * 0.5f &&
                    nearest - level.streams.begin() == static_cast<std::ptrdiff_t>(streamIndex))
                    found.push_back(index);
            }

            return found;
        }

        // The other things keep their order, so little changes in the file.
        void ReplaceBridges(Level& level, std::span<const std::size_t> oldBridges, std::span<const BridgePlace> bridges)
        {
            const std::size_t keptCount = std::min(oldBridges.size(), bridges.size());
            const auto createProp = [](const BridgePlace& bridge)
            {
                return PropPlace{.kind = PropKind::WoodenBridge,
                                 .x = bridge.place.x,
                                 .z = bridge.place.y,
                                 .headingInDegrees = bridge.headingInDegrees};
            };
            for (std::size_t index = 0; index < keptCount; ++index)
                level.props[oldBridges[index]] = createProp(bridges[index]);
            for (std::size_t index = oldBridges.size(); index > keptCount; --index)
                Erase(level.props, oldBridges[index - 1]);
            for (const BridgePlace& bridge : bridges.subspan(keptCount))
                level.props.push_back(createProp(bridge));
        }

        struct RoadCrossing
        {
            glm::vec2 place{0.0f};
            glm::vec2 direction{0.0f}; // Of the road
        };

        // Where a road crosses the stream, near to the place.
        std::optional<RoadCrossing> FindRoadCrossing(const Level& level, const Curve& stream, glm::vec2 place)
        {
            constexpr float Reach = 3.0f; // In meters
            constexpr float Step = 0.25f;

            std::optional<RoadCrossing> found;
            float shortest = Reach;
            for (const Road& road : level.roads)
            {
                const std::vector<glm::vec2> curve = World::CreateCurve(road.points);
                for (std::size_t index = 0; index + 1 < curve.size(); ++index)
                {
                    const glm::vec2 way = curve[index + 1] - curve[index];
                    const float length = glm::length(way);
                    for (float passed = 0.0f; passed < length; passed += Step)
                    {
                        const glm::vec2 onRoad = curve[index] + way * (passed / length);
                        const float distance = glm::distance(onRoad, place);
                        if (distance < shortest && glm::distance(FindNearestPlace(stream.points, onRoad).place, onRoad) < Step)
                        {
                            shortest = distance;
                            found = RoadCrossing{.place = onRoad, .direction = way / length};
                        }
                    }
                }
            }

            return found;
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
        std::vector<BridgePlace> bridges;
        for (const std::size_t index : FindBridges(level, id.index))
        {
            const PropPlace& prop = level.props[index];
            bridges.push_back(BridgePlace{.place = {prop.x, prop.z}, .headingInDegrees = prop.headingInDegrees});
        }

        return Curve{.kind = stream.kind == StreamKind::Brook ? CurveKind::Brook : CurveKind::River,
                     .points = stream.points,
                     .width = stream.width,
                     .hasEdgeStones = stream.hasEdgeStones,
                     .fords = stream.fords,
                     .bridges = std::move(bridges)};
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
            ReplaceBridges(changed.level, {}, curve.bridges);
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
        {
            ReplaceBridges(changed.level, FindBridges(level, id.index), curve.bridges);
            changed.level.streams.at(id.index) = CreateStream(curve);
        }

        return changed;
    }

    Level RemoveCurve(const Level& level, CurveID id)
    {
        Level changed = level;
        if (id.isRoad)
            Erase(changed.roads, id.index);
        else
        {
            ReplaceBridges(changed, FindBridges(level, id.index), {});
            Erase(changed.streams, id.index);
        }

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
        if (!curve.bridges.empty() && curve.width > MaxBridgedWidth)
            return std::format("the bridge is too short for more than {} m of water", MaxBridgedWidth);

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
        if (kind == CurveKind::Road)
            changed.bridges.clear();

        return changed;
    }

    Curve MovePoint(const Curve& curve, std::size_t point, glm::vec2 place)
    {
        Curve changed = curve;
        changed.points.at(point) = RoundPlace(place);
        MoveCrossings(curve, changed);

        return changed;
    }

    Curve MoveCurve(const Curve& curve, glm::vec2 shift)
    {
        Curve changed = curve;
        for (glm::vec2& point : changed.points)
            point = RoundPlace(point + shift);
        for (glm::vec2& ford : changed.fords)
            ford = RoundPlace(ford + shift);
        for (BridgePlace& bridge : changed.bridges)
            bridge.place = RoundPlace(bridge.place + shift);

        return changed;
    }

    Curve RemovePoint(const Curve& curve, std::size_t point)
    {
        Curve changed = curve;
        Erase(changed.points, point);
        MoveCrossings(curve, changed);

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
        MoveCrossings(curve, added.curve);

        return added;
    }

    NewPoint AppendPoint(const Curve& curve, glm::vec2 place)
    {
        assert(!curve.points.empty());

        const bool isAtStart =
            glm::distance(curve.points.front(), place) < glm::distance(curve.points.back(), place) && curve.points.size() > 1;
        NewPoint added{.curve = curve, .point = isAtStart ? 0 : curve.points.size()};
        added.curve.points.insert(added.curve.points.begin() + static_cast<std::ptrdiff_t>(added.point), RoundPlace(place));
        MoveCrossings(curve, added.curve);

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
                nearest = NearestPlace{
                    .place = candidate, .part = index / linesPerPart, .direction = line / std::sqrt(squaredLength)};
            }
        }

        return nearest;
    }

    BridgePlace FindCrossing(const Level& level, const Curve& stream, glm::vec2 place)
    {
        constexpr float MaxTurnInDegrees = 20.0f; // Or the bridge would not reach both banks

        const std::optional<RoadCrossing> road = FindRoadCrossing(level, stream, place);
        const NearestPlace nearest = FindNearestPlace(stream.points, road.has_value() ? road->place : place);
        float heading = CalculateHeading(glm::vec2(-nearest.direction.y, nearest.direction.x));
        if (road.has_value())
            heading += std::clamp(std::remainder(CalculateHeading(road->direction) - heading, 180.0f), -MaxTurnInDegrees,
                                  MaxTurnInDegrees);

        return BridgePlace{.place = RoundPlace(nearest.place), .headingInDegrees = RoundBridgeHeading(heading)};
    }
}
