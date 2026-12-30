#include "Renderer/GroundPieces.h"

#include "Renderer/GroundData.h"

#include <glm/common.hpp>
#include <glm/geometric.hpp>

#include <cassert>
#include <cstddef>

namespace SmallCaliber::Renderer
{
    namespace
    {
        // One pixel around the piece counts, too: so its edge is as high as the flat piece next to it.
        bool IsDugOut(const TextureLevel& map, glm::ivec2 firstPixel, glm::ivec2 lastPixel)
        {
            constexpr std::size_t BytesPerPixel = 4;
            constexpr std::size_t Blue = 2;

            const glm::ivec2 end(map.width - 1, map.height - 1);
            const glm::ivec2 first = glm::max(firstPixel - 1, glm::ivec2(0));
            const glm::ivec2 last = glm::min(lastPixel + 1, end);
            for (int row = first.y; row <= last.y; ++row)
                for (int column = first.x; column <= last.x; ++column)
                {
                    const std::size_t pixel =
                        static_cast<std::size_t>(row) * static_cast<std::size_t>(map.width) + static_cast<std::size_t>(column);
                    if (map.bytes[pixel * BytesPerPixel + Blue] != std::byte{0})
                        return true;
                }

            return false;
        }
    }

    GroundPieces FindGroundPieces(const TextureData& map, glm::vec2 mapSize)
    {
        assert(map.format == TextureFormat::RGBA && !map.levels.empty());

        constexpr float Reach = 250.0f; // In meters

        // Flat pieces lie a little over their neighbors. Otherwise single pixels between the two could stay empty.
        constexpr float Overlap = 0.02f;

        const TextureLevel& level = map.levels.front();
        const glm::ivec2 imageSize(level.width, level.height);
        const glm::ivec2 count = (imageSize + static_cast<int>(BedCellsPerSide) - 1) / static_cast<int>(BedCellsPerSide);
        const glm::vec2 pieceSize = mapSize / glm::vec2(imageSize) * static_cast<float>(BedCellsPerSide);
        const glm::vec2 lowest = mapSize * -0.5f;
        const glm::vec2 highest = lowest + glm::vec2(count) * pieceSize;

        GroundPieces pieces;
        const auto addFlat = [&](glm::vec2 from, glm::vec2 to)
        { pieces.flat.push_back(GroundPiece{.lowest = from - Overlap, .highest = to + Overlap}); };
        addFlat(glm::vec2(-Reach), glm::vec2(Reach, lowest.y));
        addFlat(glm::vec2(-Reach, highest.y), glm::vec2(Reach));
        addFlat(glm::vec2(-Reach, lowest.y), glm::vec2(lowest.x, highest.y));
        addFlat(glm::vec2(highest.x, lowest.y), glm::vec2(Reach, highest.y));

        for (int row = 0; row < count.y; ++row)
        {
            // Flat pieces next to each other become a single one.
            int firstFlat = 0;
            const auto finishFlat = [&](int column)
            {
                if (firstFlat < column)
                    addFlat(lowest + glm::vec2(firstFlat, row) * pieceSize, lowest + glm::vec2(column, row + 1) * pieceSize);
                firstFlat = column + 1;
            };
            for (int column = 0; column < count.x; ++column)
            {
                const glm::ivec2 firstPixel = glm::ivec2(column, row) * static_cast<int>(BedCellsPerSide);
                if (!IsDugOut(level, firstPixel, firstPixel + static_cast<int>(BedCellsPerSide) - 1))
                    continue;

                finishFlat(column);
                const glm::vec2 corner = lowest + glm::vec2(column, row) * pieceSize;
                pieces.bed.push_back(
                    GroundPiece{.lowest = corner, .highest = corner + pieceSize, .cellsPerSide = BedCellsPerSide});
            }
            finishFlat(count.x);
        }

        return pieces;
    }

    std::vector<GroundPieceRange> FindSeenPieces(std::span<const GroundPiece> bed, const VisibleSpace& space)
    {
        std::vector<GroundPieceRange> ranges;
        for (std::uint32_t index = 0; index < bed.size(); ++index)
        {
            const GroundPiece& piece = bed[index];
            const glm::vec2 middle = (piece.lowest + piece.highest) * 0.5f;
            const BoundingSphere sphere{
                .middle = {middle.x, 0.0f, middle.y},
                .radius = glm::distance(piece.lowest, piece.highest) * 0.5f + MaxGroundDepth,
            };
            if (!space.Contains(sphere))
                continue;

            if (!ranges.empty() && ranges.back().first + ranges.back().count == index)
                ++ranges.back().count;
            else
                ranges.push_back(GroundPieceRange{.first = index, .count = 1});
        }

        return ranges;
    }
}
