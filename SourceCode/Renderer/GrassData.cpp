#include "Renderer/GrassData.h"

#include "Renderer/Visibility.h"

#include <glm/common.hpp>
#include <glm/vec3.hpp>

#include <algorithm>
#include <array>
#include <cassert>
#include <cmath>
#include <limits>

namespace SmallCaliber::Renderer
{
    namespace
    {
        // Every index has to fit into 16 bits.
        constexpr std::uint32_t BladeCount = BladesPerSide * BladesPerSide;
        constexpr std::uint32_t BladeVertexCount = BladeCount * VerticesPerBlade;
        constexpr std::uint32_t FlowerVertexCount = FlowersPerSide * FlowersPerSide * VerticesPerFlower;
        static_assert(BladeVertexCount + FlowerVertexCount <= std::numeric_limits<std::uint16_t>::max());

        // Red is dirt and green is sand. Where they are stronger than that, no blade grows, see GrassShape.hlsli.
        constexpr int MaxBareGround = 191;

        bool HasMeadow(const TextureLevel& map, glm::ivec2 firstPixel, glm::ivec2 lastPixel)
        {
            constexpr std::size_t BytesPerPixel = 4;
            for (int row = firstPixel.y; row <= lastPixel.y; ++row)
            {
                for (int column = firstPixel.x; column <= lastPixel.x; ++column)
                {
                    const std::size_t pixel = (static_cast<std::size_t>(row) * static_cast<std::size_t>(map.width) +
                                               static_cast<std::size_t>(column)) *
                                              BytesPerPixel;
                    if (std::to_integer<int>(std::max(map.bytes[pixel], map.bytes[pixel + 1])) <= MaxBareGround)
                        return true;
                }
            }

            return false;
        }
    }

    std::vector<std::uint16_t> CreateGrassIndices()
    {
        constexpr std::uint32_t RimVertexCount = VerticesPerFlower - 1; // The first one is the middle

        std::vector<std::uint16_t> indices;
        for (std::uint32_t blade = 0; blade < BladeCount; ++blade)
        {
            // The rings go from the root to the tip, which is the last vertex.
            const auto append = [&, first = blade * VerticesPerBlade](std::uint32_t ring, std::uint32_t side)
            {
                const std::uint32_t vertex =
                    ring == RingsPerBlade ? VerticesPerBlade - 1 : ring * SidesPerBlade + side % SidesPerBlade;
                indices.push_back(static_cast<std::uint16_t>(first + vertex));
            };
            for (std::uint32_t ring = 0; ring < RingsPerBlade; ++ring)
            {
                for (std::uint32_t side = 0; side < SidesPerBlade; ++side)
                {
                    append(ring, side);
                    append(ring, side + 1);
                    append(ring + 1, side);
                    if (ring + 1 == RingsPerBlade)
                        continue;

                    append(ring + 1, side);
                    append(ring, side + 1);
                    append(ring + 1, side + 1);
                }
            }
        }

        for (std::uint32_t flower = 0; flower < FlowersPerSide * FlowersPerSide; ++flower)
        {
            const std::uint32_t middle = BladeVertexCount + flower * VerticesPerFlower;
            for (std::uint32_t rim = 0; rim < RimVertexCount; ++rim)
            {
                indices.push_back(static_cast<std::uint16_t>(middle));
                indices.push_back(static_cast<std::uint16_t>(middle + 1 + rim));
                indices.push_back(static_cast<std::uint16_t>(middle + 1 + (rim + 1) % RimVertexCount));
            }
        }

        return indices;
    }

    std::vector<glm::ivec2> FindGrassTiles(const TextureData& map, glm::vec2 mapSize)
    {
        assert(map.format == TextureFormat::RGBA && !map.levels.empty());

        constexpr float ReachBehindMap = 24.0f; // In meters

        const TextureLevel& level = map.levels.front();
        const glm::ivec2 lastPixel(level.width - 1, level.height - 1);
        const glm::vec2 pixelsPerMeter = glm::vec2(level.width, level.height) / mapSize;
        const auto findPixel = [&](glm::vec2 place)
        {
            // What lies at the edge of the map goes on behind it.
            return glm::clamp(glm::ivec2(glm::floor((place + mapSize * 0.5f) * pixelsPerMeter)), glm::ivec2(0), lastPixel);
        };

        const glm::ivec2 reach(glm::ceil((mapSize * 0.5f + ReachBehindMap) / GrassTileLength));
        std::vector<glm::ivec2> tiles;
        for (int row = -reach.y; row < reach.y; ++row)
        {
            for (int column = -reach.x; column < reach.x; ++column)
            {
                const glm::vec2 corner = glm::vec2(column, row) * GrassTileLength;
                if (HasMeadow(level, findPixel(corner), findPixel(corner + GrassTileLength)))
                    tiles.emplace_back(column, row);
            }
        }

        return tiles;
    }

    void SelectSeenTiles(std::span<const glm::ivec2> tiles, const glm::mat4& viewProjection, std::vector<glm::ivec2>& seen)
    {
        // Around the tile with its highest blades, also when the wind bends them over its edge.
        constexpr float MiddleHeight = 0.4f;
        constexpr float Radius = 2.4f;

        const VisibleSpace space(viewProjection);
        seen.clear();
        for (const glm::ivec2 tile : tiles)
        {
            const glm::vec2 middle = (glm::vec2(tile) + 0.5f) * GrassTileLength;
            if (space.Contains(BoundingSphere{.middle = {middle.x, MiddleHeight, middle.y}, .radius = Radius}))
                seen.push_back(tile);
        }
    }
}
