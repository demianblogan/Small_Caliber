#pragma once

#include <glm/vec2.hpp>
#include <glm/vec4.hpp>

#include <cstddef>
#include <span>
#include <vector>

namespace SmallCaliber::Renderer
{
    // Where the surface of all water lies, in meters: a little below the meadow. The same number is in GroundShape.hlsli.
    constexpr float WaterHeight = -0.10f;

    // A point in the middle of a brook. Lengths are in meters.
    struct WaterPoint
    {
        glm::vec2 place{0.0f};  // X and Z
        glm::vec2 across{0.0f}; // The direction to the bank on the right side of the current
        float distance = 0.0f;  // From the first point along the brook
        float ford = 0.0f;      // 1 in the middle of a ford, where the water is clearer and calmer

        [[nodiscard]] bool operator==(const WaterPoint&) const = default;
    };

    // Something round that stands in the water. The current goes around it.
    struct WaterStone
    {
        glm::vec2 place{0.0f};
        float radius = 0.0f;

        [[nodiscard]] bool operator==(const WaterStone&) const = default;
    };

    // Water that flows from its first point to its last one.
    struct WaterStream
    {
        std::vector<WaterPoint> points; // At least two, close together
        std::vector<WaterStone> stones;
        float halfWidth = 0.0f; // Away from the fords
        float speed = 0.0f;     // In the middle, in meters per second

        [[nodiscard]] bool operator==(const WaterStream&) const = default;
    };

    // The streams in the form that Water.hlsl reads.
    struct WaterRows
    {
        std::vector<glm::vec4> rows; // First all segments, four rows for each, then the stones
        std::size_t segmentCount = 0;
    };

    // Between two points lies a segment. Every segment knows only the stones that change its water, so a pixel does not have
    // to look at all of them.
    [[nodiscard]] WaterRows CreateWaterRows(std::span<const WaterStream> streams);
}
