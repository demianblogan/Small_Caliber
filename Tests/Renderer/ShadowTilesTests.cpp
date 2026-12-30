#include "Renderer/ShadowTiles.h"

#include <glm/ext/matrix_transform.hpp>
#include <gtest/gtest.h>

#include <bit>

namespace SmallCaliber::Renderer
{
    namespace
    {
        // The sun looks along Z, and a tile is one meter wide.
        constexpr int TileCount = 64;
        const SunView View{
            .viewProjection = glm::scale(glm::mat4(1.0f), glm::vec3(2.0f / TileCount)),
            .width = static_cast<float>(TileCount),
        };

        bool IsUsed(const std::vector<std::uint32_t>& tiles, int column, int row)
        {
            const auto index = static_cast<std::size_t>(row * TileCount + column);

            return (tiles.at(index / 32) >> (index % 32) & 1u) != 0;
        }

        int CountUsed(const std::vector<std::uint32_t>& tiles)
        {
            int count = 0;
            for (const std::uint32_t number : tiles)
                count += std::popcount(number);

            return count;
        }
    }

    TEST(ShadowTilesTests, WithoutThingsNoTileIsUsed)
    {
        const std::vector<std::uint32_t> tiles = FindUsedShadowTiles({}, View, TileCount);

        EXPECT_EQ(tiles.size(), 128u);
        EXPECT_EQ(CountUsed(tiles), 0);
    }

    TEST(ShadowTilesTests, SmallThingUsesItsTile)
    {
        // Up in the world is up in the map, and the rows are counted from the top.
        const BoundingSphere sphere{.middle = {-31.5f, 30.5f, 0.0f}, .radius = 0.1f};
        const std::vector<std::uint32_t> tiles = FindUsedShadowTiles({&sphere, 1}, View, TileCount);

        EXPECT_TRUE(IsUsed(tiles, 0, 1));
        EXPECT_EQ(CountUsed(tiles), 1);
    }

    TEST(ShadowTilesTests, LargeThingUsesARoundArea)
    {
        const BoundingSphere sphere{.middle = {0.5f, -0.5f, 0.0f}, .radius = 10.0f};
        const std::vector<std::uint32_t> tiles = FindUsedShadowTiles({&sphere, 1}, View, TileCount);

        EXPECT_TRUE(IsUsed(tiles, 32, 32));
        EXPECT_TRUE(IsUsed(tiles, 32, 22));
        EXPECT_TRUE(IsUsed(tiles, 42, 32));
        EXPECT_TRUE(IsUsed(tiles, 39, 39));
        EXPECT_FALSE(IsUsed(tiles, 41, 41)); // The corner of the square around it
        EXPECT_FALSE(IsUsed(tiles, 32, 21));
    }

    TEST(ShadowTilesTests, ThingAtTheBorderUsesOnlyTilesOfTheMap)
    {
        const BoundingSphere sphere{.middle = {32.0f, 32.0f, 0.0f}, .radius = 1.5f};
        const std::vector<std::uint32_t> tiles = FindUsedShadowTiles({&sphere, 1}, View, TileCount);

        EXPECT_TRUE(IsUsed(tiles, 63, 0));
        EXPECT_TRUE(IsUsed(tiles, 62, 0));
        EXPECT_FALSE(IsUsed(tiles, 0, 1));
        EXPECT_LE(CountUsed(tiles), 4);
    }
}
