#include "Renderer/WaterData.h"

#include <glm/geometric.hpp>

#include <algorithm>
#include <limits>

namespace SmallCaliber::Renderer
{
    namespace
    {
        // Where a stone is in the axes of its stream.
        struct StoneInStream
        {
            float distance = 0.0f; // Along the stream
            float across = 0.0f;
            float radius = 0.0f;
        };

        StoneInStream FindInStream(const WaterStone& stone, const std::vector<WaterPoint>& points)
        {
            StoneInStream result{.radius = stone.radius};
            float shortestWay = std::numeric_limits<float>::max();
            for (std::size_t index = 0; index + 1 < points.size(); ++index)
            {
                const WaterPoint& start = points[index];
                const glm::vec2 line = points[index + 1].place - start.place;
                const float share = std::clamp(glm::dot(stone.place - start.place, line) / glm::dot(line, line), 0.0f, 1.0f);
                const glm::vec2 way = stone.place - (start.place + line * share);
                if (glm::length(way) >= shortestWay)
                    continue;

                shortestWay = glm::length(way);
                result.distance = start.distance + (points[index + 1].distance - start.distance) * share;
                result.across = glm::dot(way, start.across);
            }

            return result;
        }
    }

    WaterRows CreateWaterRows(std::span<const WaterStream> streams)
    {
        // How far a stone changes the water, in meters. The same numbers are in Water.hlsl.
        constexpr float ReachUpstream = 1.0f;
        constexpr float ReachDownstream = 3.2f;
        constexpr std::size_t RowsPerSegment = 4;

        WaterRows result;
        for (const WaterStream& stream : streams)
            result.segmentCount += stream.points.empty() ? 0 : stream.points.size() - 1;
        result.rows.reserve(result.segmentCount * RowsPerSegment);

        std::vector<glm::vec4> stoneRows;
        for (const WaterStream& stream : streams)
        {
            std::vector<StoneInStream> stones;
            for (const WaterStone& stone : stream.stones)
                stones.push_back(FindInStream(stone, stream.points));

            for (std::size_t index = 0; index + 1 < stream.points.size(); ++index)
            {
                const WaterPoint& start = stream.points[index];
                const WaterPoint& end = stream.points[index + 1];

                const std::size_t firstStone = result.segmentCount * RowsPerSegment + stoneRows.size();
                std::size_t stoneCount = 0;
                for (std::size_t number = 0; number < stones.size(); ++number)
                {
                    const StoneInStream& stone = stones[number];
                    if (end.distance < stone.distance - stone.radius - ReachUpstream ||
                        start.distance > stone.distance + stone.radius + ReachDownstream)
                        continue;

                    // The number makes the foam of every stone look different.
                    stoneRows.emplace_back(stone.distance, stone.across, stone.radius, static_cast<float>(number));
                    ++stoneCount;
                }

                result.rows.emplace_back(start.place, start.across);
                result.rows.emplace_back(end.place, end.across);
                result.rows.emplace_back(start.distance, end.distance, static_cast<float>(firstStone),
                                         static_cast<float>(stoneCount));
                result.rows.emplace_back(start.ford, end.ford, stream.speed, stream.halfWidth);
            }
        }
        result.rows.append_range(stoneRows);

        return result;
    }
}
