#pragma once

#include "Gameplay/Level.h"

#include <glm/vec2.hpp>

#include <cstddef>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace SmallCaliber::Editor
{
    enum class CurveKind
    {
        Road,
        Brook,
        River,
    };

    // Where a tank gets over a stream.
    struct BridgePlace
    {
        glm::vec2 place{0.0f}; // Of its middle
        float headingInDegrees = 0.0f;

        [[nodiscard]] bool operator==(const BridgePlace&) const = default;
    };

    // A road or a stream. In the editor both are the same: points with a smooth curve through them.
    struct Curve
    {
        CurveKind kind = CurveKind::Road;
        std::vector<glm::vec2> points;
        float width = 1.0f;
        bool hasGrassStrip = true;        // Only of a road
        bool hasEdgeStones = true;        // Only of a brook or a river
        std::vector<glm::vec2> fords;     // Only of a brook
        std::vector<BridgePlace> bridges; // Things of the level that lie on this stream, so that they go along with it

        [[nodiscard]] bool operator==(const Curve&) const = default;
    };

    // Which one of the level it is: its number in the list of the roads or of the streams.
    struct CurveID
    {
        bool isRoad = true;
        std::size_t index = 0;

        [[nodiscard]] bool operator==(const CurveID&) const = default;
    };

    struct WidthLimits
    {
        float min = 0.0f;
        float usual = 0.0f;
        float max = 0.0f;
    };

    // The bridge has only one length. It needs dry ground under both ends, also if it does not lie quite straight.
    constexpr float MaxBridgedWidth = 10.0f;

    // In meters.
    [[nodiscard]] WidthLimits GetWidthLimits(CurveKind kind);

    [[nodiscard]] std::vector<CurveID> CollectCurves(const Gameplay::Level& level);
    [[nodiscard]] Curve GetCurve(const Gameplay::Level& level, CurveID id);

    struct ChangedCurve
    {
        Gameplay::Level level;
        CurveID id; // A road that becomes a river gets into the other list
    };

    [[nodiscard]] ChangedCurve AddCurve(const Gameplay::Level& level, const Curve& curve);
    [[nodiscard]] ChangedCurve ReplaceCurve(const Gameplay::Level& level, CurveID id, const Curve& curve);

    // Without a stream its bridges are gone, too.
    [[nodiscard]] Gameplay::Level RemoveCurve(const Gameplay::Level& level, CurveID id);

    // Says why a level cannot have this curve, or nothing if it can.
    [[nodiscard]] std::optional<std::string> FindCurveMistake(const Curve& curve);

    // Another kind has another width. Only a brook has fords, and a road has no bridges.
    [[nodiscard]] Curve ChangeKind(const Curve& curve, CurveKind kind);

    // Fords and bridges go along: after every change of the points they lie on the curve again, and a bridge has kept its
    // angle to it.
    [[nodiscard]] Curve MovePoint(const Curve& curve, std::size_t point, glm::vec2 place);
    [[nodiscard]] Curve MoveCurve(const Curve& curve, glm::vec2 shift);
    [[nodiscard]] Curve RemovePoint(const Curve& curve, std::size_t point);

    // The water flows the other way.
    [[nodiscard]] Curve TurnAround(const Curve& curve);

    struct NewPoint
    {
        Curve curve;
        std::size_t point = 0; // Its number
    };

    // Between two points, where the curve is the nearest to the place.
    [[nodiscard]] NewPoint InsertPoint(const Curve& curve, glm::vec2 place);

    // Makes the curve longer at the end that is nearer to the place.
    [[nodiscard]] NewPoint AppendPoint(const Curve& curve, glm::vec2 place);

    struct NearestPlace
    {
        glm::vec2 place{0.0f};
        std::size_t part = 0;            // Number of the point before it
        glm::vec2 direction{1.0f, 0.0f}; // Of the curve there, one meter long
    };

    // The nearest place on the smooth curve through at least two points.
    [[nodiscard]] NearestPlace FindNearestPlace(std::span<const glm::vec2> points, glm::vec2 place);

    // Where a bridge or a ford would go that the designer wants at the place: into the middle of the stream, and across it.
    // If a road crosses the water nearby, it leads over it.
    [[nodiscard]] BridgePlace FindCrossing(const Gameplay::Level& level, const Curve& stream, glm::vec2 place);
}
