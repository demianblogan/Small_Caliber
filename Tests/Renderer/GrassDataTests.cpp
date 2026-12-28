#include "Renderer/Camera.h"
#include "Renderer/GrassData.h"

#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cstddef>

namespace SmallCaliber::Renderer
{
    namespace
    {
        // One pixel for every meter.
        constexpr int MapWidth = 64;
        constexpr int MapDepth = 32;
        constexpr glm::vec2 MapSize(MapWidth, MapDepth);

        // Bare earth on the left half, meadow on the right one.
        TextureData CreateHalfMap()
        {
            TextureLevel level{.width = MapWidth, .height = MapDepth};
            for (int row = 0; row < MapDepth; ++row)
                for (int column = 0; column < MapWidth; ++column)
                    for (const int value : {column < MapWidth / 2 ? 255 : 0, 0, 0, 255})
                        level.bytes.push_back(static_cast<std::byte>(value));

            return TextureData{.levels = {level}};
        }
    }

    TEST(GrassDataTests, TrianglesUseEveryVertexOfTheTile)
    {
        constexpr std::size_t VertexCount =
            BladesPerSide * BladesPerSide * VerticesPerBlade + FlowersPerSide * FlowersPerSide * VerticesPerFlower;
        const std::vector<std::uint16_t> indices = CreateGrassIndices();
        ASSERT_EQ(indices.size() % 3, 0u);

        std::vector<bool> isUsed(VertexCount);
        for (const std::uint16_t index : indices)
        {
            ASSERT_LT(index, VertexCount);
            isUsed[index] = true;
        }
        EXPECT_TRUE(std::ranges::all_of(isUsed, [](bool isVertexUsed) { return isVertexUsed; }));
    }

    TEST(GrassDataTests, NoTilesOnBareEarth)
    {
        const std::vector<glm::ivec2> tiles = FindGrassTiles(CreateHalfMap(), MapSize);

        ASSERT_FALSE(tiles.empty());
        for (const glm::ivec2 tile : tiles)
            EXPECT_GE(tile.x, -1); // The tile -1 touches the meadow with its edge
        EXPECT_TRUE(std::ranges::contains(tiles, glm::ivec2(0, 0)));
    }

    TEST(GrassDataTests, MeadowGoesOnBehindTheMap)
    {
        const std::vector<glm::ivec2> tiles = FindGrassTiles(CreateHalfMap(), MapSize);

        EXPECT_TRUE(std::ranges::contains(tiles, glm::ivec2(20, 0)));
        EXPECT_FALSE(std::ranges::contains(tiles, glm::ivec2(-20, 0)));
    }

    TEST(GrassDataTests, OnlySeenTilesAreSelected)
    {
        // From 20 m above the origin a little to the side.
        const glm::mat4 viewProjection =
            CalculateViewProjection(Camera{.position = {0.0f, 20.0f, 5.0f}, .target = {0.0f, 0.0f, 0.0f}}, 1.5f);
        const std::array tiles{glm::ivec2(0, 0), glm::ivec2(-1, -1), glm::ivec2(100, 0), glm::ivec2(0, -100)};

        std::vector<glm::ivec2> seen{glm::ivec2(7, 7)};
        SelectSeenTiles(tiles, viewProjection, seen);

        EXPECT_EQ(seen, (std::vector{glm::ivec2(0, 0), glm::ivec2(-1, -1)}));
    }
}
