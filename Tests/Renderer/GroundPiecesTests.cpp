#include "Renderer/GroundPieces.h"

#include <gtest/gtest.h>

#include <cstddef>
#include <vector>

namespace SmallCaliber::Renderer
{
    namespace
    {
        constexpr int Side = 64;               // In pixels
        constexpr glm::vec2 MapSize(8.0f);     // In meters: a piece has 2 m
        constexpr std::size_t AroundCount = 4; // Pieces outside of the map

        TextureData CreateMap()
        {
            return TextureData{
                .levels = {TextureLevel{.width = Side, .height = Side, .bytes = std::vector<std::byte>(Side * Side * 4)}}};
        }

        void DigOut(TextureData& map, int column, int row)
        {
            map.levels.front().bytes[static_cast<std::size_t>(row * Side + column) * 4 + 2] = std::byte{50};
        }

        // How many pieces lie over a place.
        int CountPieces(const std::vector<GroundPiece>& pieces, glm::vec2 place)
        {
            int count = 0;
            for (const GroundPiece& piece : pieces)
                if (place.x > piece.lowest.x && place.x < piece.highest.x && place.y > piece.lowest.y &&
                    place.y < piece.highest.y)
                    ++count;

            return count;
        }
    }

    TEST(GroundPiecesTests, FlatGroundNeedsOnlyAFewPieces)
    {
        const GroundPieces pieces = FindGroundPieces(CreateMap(), MapSize);

        EXPECT_TRUE(pieces.bed.empty());
        EXPECT_EQ(pieces.flat.size(), AroundCount + 4); // One for each row
    }

    TEST(GroundPiecesTests, EveryPlaceIsCoveredOnce)
    {
        TextureData map = CreateMap();
        DigOut(map, 24, 24);
        const GroundPieces pieces = FindGroundPieces(map, MapSize);

        ASSERT_EQ(pieces.bed.size(), 1);
        EXPECT_EQ(pieces.bed.front().lowest, glm::vec2(-2.0f));
        EXPECT_EQ(pieces.bed.front().highest, glm::vec2(0.0f));
        for (float x = -19.0f; x < 20.0f; x += 2.0f)
            for (float z = -19.0f; z < 20.0f; z += 2.0f)
                EXPECT_EQ(CountPieces(pieces.flat, glm::vec2(x, z)) + CountPieces(pieces.bed, glm::vec2(x, z)), 1)
                    << x << " " << z;
    }

    // Otherwise there would be a step between the two.
    TEST(GroundPiecesTests, PieceNextToAHoleIsNotFlat)
    {
        TextureData map = CreateMap();
        DigOut(map, 31, 20);

        EXPECT_EQ(FindGroundPieces(map, MapSize).bed.size(), 2);
    }

    TEST(GroundPiecesTests, OnlyPiecesInThePictureAreSeen)
    {
        // Looks down and shows 10 m to every side.
        const VisibleSpace space(glm::mat4(glm::vec4(0.1f, 0.0f, 0.0f, 0.0f), glm::vec4(0.0f, 0.0f, 1.0f, 0.0f),
                                           glm::vec4(0.0f, 0.1f, 0.0f, 0.0f), glm::vec4(0.0f, 0.0f, 0.0f, 1.0f)));
        const auto createPiece = [](float x)
        { return GroundPiece{.lowest = {x, 0.0f}, .highest = {x + 2.0f, 2.0f}, .cellsPerSide = BedCellsPerSide}; };
        const std::vector<GroundPiece> bed{createPiece(-30.0f), createPiece(-9.0f), createPiece(4.0f), createPiece(20.0f),
                                           createPiece(9.0f)}; // The last one is cut by the edge

        EXPECT_EQ(FindSeenPieces(bed, space), (std::vector<GroundPieceRange>{{1, 2}, {4, 1}}));
        EXPECT_TRUE(FindSeenPieces({}, space).empty());
    }
}
