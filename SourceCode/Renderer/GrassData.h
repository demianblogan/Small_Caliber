#pragma once

#include "Renderer/TextureData.h"

#include <glm/mat4x4.hpp>
#include <glm/vec2.hpp>

#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

namespace SmallCaliber::Renderer
{
    // The grass stands in square tiles. The video card works out by itself what every blade of a tile looks like, see
    // GrassPlants.hlsl. So nothing is stored for a blade, and the processor only has to say which tiles are seen.

    constexpr float GrassTileLength = 2.0f; // In meters

    // How a tile is made. The same numbers are in GrassPlant.hlsli.
    constexpr std::uint32_t BladesPerSide = 9;
    constexpr std::uint32_t SidesPerBlade = 4; // A blade is a bent tube with a round tip
    constexpr std::uint32_t RingsPerBlade = 3;
    constexpr std::uint32_t VerticesPerBlade = SidesPerBlade * RingsPerBlade + 1;
    constexpr std::uint32_t FlowersPerSide = 2; // Many of the places stay empty
    constexpr std::uint32_t VerticesPerFlower = 19;
    constexpr std::uint32_t PlantsPerTile = BladesPerSide * BladesPerSide + FlowersPerSide * FlowersPerSide;

    // The triangles of a whole tile: first all blades, then all flowers.
    [[nodiscard]] std::vector<std::uint16_t> CreateGrassIndices();

    // All tiles with a piece of meadow. A tile is named by its place in a row and in a column: the tile (0, 0) begins at the
    // origin and goes on to +X and +Z. The map is the one of GroundLayout. Around it the meadow goes on as far as the camera
    // can look over the edge.
    [[nodiscard]] std::vector<glm::ivec2> FindGrassTiles(const TextureData& map, glm::vec2 mapSize);

    // Replaces the content of the list by the tiles that can be seen. The matrix takes a point of the world to its place in
    // the picture.
    void SelectSeenTiles(std::span<const glm::ivec2> tiles, const glm::mat4& viewProjection, std::vector<glm::ivec2>& seen);
}
