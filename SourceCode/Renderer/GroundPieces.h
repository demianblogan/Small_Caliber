#pragma once

#include "Renderer/TextureData.h"

#include <glm/vec2.hpp>

#include <cstdint>
#include <vector>

namespace SmallCaliber::Renderer
{
    // How many cells the side of a piece with a bed of a brook has. One is as large as a pixel of the map.
    constexpr std::uint32_t BedCellsPerSide = 16;

    // A rectangle of the ground, in meters. GroundSurface.hlsli reads the same struct.
    struct GroundPiece
    {
        glm::vec2 lowest{0.0f};
        glm::vec2 highest{0.0f};
        std::uint32_t cellsPerSide = 1; // Every cell is two triangles
    };

    // Most of the ground is flat and needs only a few large pieces. Where it is dug out, it is made of many small cells.
    struct GroundPieces
    {
        std::vector<GroundPiece> flat;
        std::vector<GroundPiece> bed;
    };

    // The map is the one of GroundLayout. Around it the ground goes on, flat and far larger than any picture at its edge.
    [[nodiscard]] GroundPieces FindGroundPieces(const TextureData& map, glm::vec2 mapSize);
}
