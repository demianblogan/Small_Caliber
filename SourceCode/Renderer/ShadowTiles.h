#pragma once

#include "Renderer/SunView.h"
#include "Renderer/Visibility.h"

#include <cstdint>
#include <span>
#include <vector>

namespace SmallCaliber::Renderer
{
    // The shadow map is divided into square tiles. Every bit tells whether something in a tile may throw a shadow: bit 0 of
    // the first number is the upper left tile, the next one lies to the right of it. The video card leaves out the empty
    // tiles, see ShadowTiles.hlsl.
    //
    // The balls are around everything that throws a shadow. "tileCount" is the number of the tiles at a side, a multiple
    // of 32.
    [[nodiscard]] std::vector<std::uint32_t> FindUsedShadowTiles(std::span<const BoundingSphere> spheres, const SunView& view,
                                                                 int tileCount);
}
