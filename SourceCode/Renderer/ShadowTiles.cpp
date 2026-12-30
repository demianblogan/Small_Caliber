#include "Renderer/ShadowTiles.h"

#include <glm/vec2.hpp>
#include <glm/vec4.hpp>

#include <algorithm>
#include <cassert>
#include <cmath>
#include <cstddef>

namespace SmallCaliber::Renderer
{
    namespace
    {
        constexpr int BitCount = 32;

        // Sets the bits from the first to the last column, a whole number at once.
        void MarkColumns(std::span<std::uint32_t> row, int firstColumn, int lastColumn)
        {
            constexpr std::uint32_t AllBits = 0xFFFFFFFF;
            for (int index = firstColumn / BitCount; index * BitCount <= lastColumn; ++index)
            {
                const int first = std::max(firstColumn - index * BitCount, 0);
                const int last = std::min(lastColumn - index * BitCount, BitCount - 1);
                row[static_cast<std::size_t>(index)] |= (AllBits << first) & (AllBits >> (BitCount - 1 - last));
            }
        }
    }

    std::vector<std::uint32_t> FindUsedShadowTiles(std::span<const BoundingSphere> spheres, const SunView& view, int tileCount)
    {
        assert(tileCount > 0 && tileCount % BitCount == 0);

        // The balls do not know that the wind makes branches tremble.
        constexpr float Trembling = 0.2f; // In meters

        const float tilesPerMeter = static_cast<float>(tileCount) / view.width;
        std::vector<std::uint32_t> tiles(static_cast<std::size_t>(tileCount) * tileCount / BitCount, 0);
        const auto rowSize = static_cast<std::size_t>(tileCount / BitCount);
        for (const BoundingSphere& sphere : spheres)
        {
            // Rows are counted from the top.
            const glm::vec4 place = view.viewProjection * glm::vec4(sphere.middle, 1.0f);
            const glm::vec2 middle = (glm::vec2(place.x, -place.y) * 0.5f + 0.5f) * static_cast<float>(tileCount);
            const float radius = (sphere.radius + Trembling) * tilesPerMeter;

            const int firstRow = std::max(static_cast<int>(std::floor(middle.y - radius)), 0);
            const int lastRow = std::min(static_cast<int>(std::floor(middle.y + radius)), tileCount - 1);
            for (int row = firstRow; row <= lastRow; ++row)
            {
                // Where the circle is widest within the row.
                const float distance = middle.y - std::clamp(middle.y, static_cast<float>(row), static_cast<float>(row + 1));
                const float halfWidth = std::sqrt(std::max(radius * radius - distance * distance, 0.0f));

                const int firstColumn = std::max(static_cast<int>(std::floor(middle.x - halfWidth)), 0);
                const int lastColumn = std::min(static_cast<int>(std::floor(middle.x + halfWidth)), tileCount - 1);
                MarkColumns(std::span(tiles).subspan(static_cast<std::size_t>(row * tileCount / BitCount), rowSize),
                            firstColumn, lastColumn);
            }
        }

        return tiles;
    }
}
