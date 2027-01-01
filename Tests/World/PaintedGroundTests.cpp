#include "World/GroundMap.h"
#include "World/PaintedGround.h"

#include <glm/vec2.hpp>
#include <gtest/gtest.h>

#include <array>
#include <cstddef>

namespace SmallCaliber::World
{
    namespace
    {
        using Color = std::array<int, 4>; // The last one is stubble

        // A black picture with a rectangle; the second corner does not belong to it any more.
        Renderer::ImageData CreatePicture(glm::ivec2 size, glm::ivec2 first, glm::ivec2 second, const Color& color)
        {
            Renderer::ImageData image{.width = size.x, .height = size.y};
            image.pixels.resize(static_cast<std::size_t>(size.x * size.y * 4));
            for (int y = first.y; y < second.y; ++y)
                for (int x = first.x; x < second.x; ++x)
                    for (std::size_t channel = 0; channel < color.size(); ++channel)
                        image.pixels[static_cast<std::size_t>((y * size.x + x) * 4) + channel] =
                            static_cast<std::byte>(color[channel]);

            return image;
        }
    }

    TEST(PaintedGroundTests, BlackPictureIsNothing)
    {
        EXPECT_EQ(CreatePaintedGround(CreatePicture({8, 6}, {0, 0}, {0, 0}, {})), nullptr);
    }

    TEST(PaintedGroundTests, MiddleStaysWhenTheEdgesAreCut)
    {
        // Up to 6 pixels to the right of the middle and 2 above it.
        const Renderer::ImageData picture = CreatePicture({40, 40}, {22, 18}, {26, 20}, {255, 0, 0});

        const PaintedGround paint = CreatePaintedGround(picture);

        ASSERT_NE(paint, nullptr);
        EXPECT_EQ(paint->width, 12);
        EXPECT_EQ(paint->height, 4);
        for (const glm::vec2 place : {glm::vec2(1.0f, -0.25f), glm::vec2(0.5f, -0.1f), glm::vec2(-1.0f, 0.25f)})
            EXPECT_NEAR(ReadPaint(*paint, place).dirt, ReadPaint(picture, place).dirt, 0.0001f);
        EXPECT_FLOAT_EQ(ReadPaint(*paint, {1.0f, -0.25f}).dirt, 1.0f);
        EXPECT_FLOAT_EQ(ReadPaint(*paint, {100.0f, 0.0f}).dirt, 0.0f);
    }

    TEST(PaintedGroundTests, SmallerAndLargerPicturesOfTheSameAreEqual)
    {
        const PaintedGround small = CreatePaintedGround(CreatePicture({20, 20}, {4, 4}, {8, 8}, {0, 255, 0}));
        const PaintedGround large = CreatePaintedGround(CreatePicture({30, 40}, {9, 14}, {13, 18}, {0, 255, 0}));

        EXPECT_EQ(*small, *large);
    }

    TEST(PaintedGroundTests, PaintCoversWhatWasThereBefore)
    {
        GroundMap map(glm::vec2(60.0f));
        map.PaintSand({0.0f, 0.0f}, {25.0f, 25.0f}, 0.0f);

        // Meadow at the left, earth at the right, both 10 m wide.
        map.Paint(*CreatePaintedGround(CreatePicture({80, 80}, {0, 0}, {40, 80}, {0, 0, 255})));
        map.Paint(*CreatePaintedGround(CreatePicture({80, 80}, {40, 0}, {80, 80}, {255, 0, 0})));

        EXPECT_FLOAT_EQ(map.Read({-5.0f, 0.0f}).sand, 0.0f);
        EXPECT_FLOAT_EQ(map.Read({-5.0f, 0.0f}).dirt, 0.0f);
        EXPECT_FLOAT_EQ(map.Read({5.0f, 0.0f}).sand, 0.0f);
        EXPECT_FLOAT_EQ(map.Read({5.0f, 0.0f}).dirt, 1.0f);
        EXPECT_FLOAT_EQ(map.Read({15.0f, 0.0f}).sand, 1.0f); // Nothing is painted there
    }

    TEST(PaintedGroundTests, FieldStaysAFieldBesideARoad)
    {
        GroundMap map(glm::vec2(60.0f));
        map.Paint(*CreatePaintedGround(CreatePicture({160, 160}, {0, 0}, {160, 160}, {0, 0, 0, 255})));
        map.PaintRoad(std::array{glm::vec2(0.0f, -30.0f), glm::vec2(0.0f, 30.0f)}, 4.0f, false);

        EXPECT_FLOAT_EQ(map.Read({10.0f, 0.0f}).stubble, 1.0f);
        EXPECT_FLOAT_EQ(map.Read({0.0f, 0.0f}).stubble, 0.0f);
        EXPECT_FLOAT_EQ(map.Read({0.0f, 0.0f}).dirt, 1.0f);
        const GroundShares edge = map.Read({2.0f, 0.0f});
        EXPECT_NEAR(edge.dirt + edge.stubble, 1.0f, 0.02f);

        // Meadow takes it away.
        map.Paint(*CreatePaintedGround(CreatePicture({80, 80}, {40, 0}, {80, 80}, {0, 0, 255})));
        EXPECT_FLOAT_EQ(map.Read({5.0f, 0.0f}).stubble, 0.0f);
        EXPECT_FLOAT_EQ(map.Read({-15.0f, 0.0f}).stubble, 1.0f);
    }

    TEST(PaintedGroundTests, StubbleIsTurnedRoundInTheFile)
    {
        const Renderer::ImageData picture = CreatePicture({4, 4}, {0, 0}, {2, 4}, {0, 0, 0, 255});

        const Renderer::ImageData file = InvertStubble(picture);

        EXPECT_EQ(file.pixels[3], std::byte{0});
        EXPECT_EQ(file.pixels[2 * 4 + 3], std::byte{255}); // An ordinary opaque pixel where there is none
        EXPECT_EQ(InvertStubble(file), picture);
    }

    TEST(PaintedGroundTests, PictureMayBeLargerThanTheMap)
    {
        GroundMap map(glm::vec2(10.0f));

        map.Paint(*CreatePaintedGround(CreatePicture({200, 200}, {0, 0}, {200, 200}, {0, 255, 0})));

        EXPECT_FLOAT_EQ(map.Read({4.9f, -4.9f}).sand, 1.0f);
    }
}
