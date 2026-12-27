#include "Renderer/ImageData.h"

#include <gtest/gtest.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

namespace SmallCaliber::Renderer
{
    namespace
    {
        ImageData CreateImage(int width, int height, const std::vector<std::uint8_t>& values)
        {
            const auto bytes = std::as_bytes(std::span(values));

            return ImageData{.width = width, .height = height, .pixels = std::vector(bytes.begin(), bytes.end())};
        }
    }

    TEST(ImageDataTests, MipLevelsGoDownToOnePixel)
    {
        const std::vector<ImageData> levels =
            CreateMipLevels(CreateImage(8, 2, std::vector<std::uint8_t>(8 * 2 * 4, 100)), ColorSpace::Linear);

        ASSERT_EQ(levels.size(), 4);
        EXPECT_EQ(levels[1].width, 4);
        EXPECT_EQ(levels[1].height, 1);
        EXPECT_EQ(levels[3].width, 1);
        EXPECT_EQ(levels[3].height, 1);
        EXPECT_EQ(levels[3].pixels, std::vector(4, std::byte{100}));
    }

    TEST(ImageDataTests, ColorsAreAveragedAsLight)
    {
        // Black and white pixels. Half of the light of white is 188 in sRGB and not 128; the alpha is an ordinary number.
        const ImageData image = CreateImage(2, 1, {0, 0, 0, 0, 255, 255, 255, 255});

        const std::vector expectedColor{std::byte{188}, std::byte{188}, std::byte{188}, std::byte{128}};
        EXPECT_EQ(CreateMipLevels(image, ColorSpace::sRGB)[1].pixels, expectedColor);
        EXPECT_EQ(CreateMipLevels(image, ColorSpace::Linear)[1].pixels, std::vector(4, std::byte{128}));
    }

    TEST(ImageDataTests, SmallerCopiesDoNotChangeAPlainColor)
    {
        // The dark values are the hardest: they lie close together in linear numbers.
        for (int value = 0; value < 256; ++value)
        {
            const auto level = static_cast<std::uint8_t>(value);
            const ImageData image = CreateImage(2, 1, {level, level, level, level, level, level, level, level});

            EXPECT_EQ(CreateMipLevels(image, ColorSpace::sRGB)[1].pixels, std::vector(4, std::byte{level}));
        }
    }

    TEST(ImageDataTests, WrittenPictureIsReadUnchanged)
    {
        const ImageData image = CreateImage(2, 1, {10, 20, 30, 255, 200, 100, 0, 255});

        const auto file = EncodeImage(image);
        ASSERT_TRUE(file.has_value());
        const auto decoded = DecodeImage(*file);

        ASSERT_TRUE(decoded.has_value());
        EXPECT_EQ(decoded->width, 2);
        EXPECT_EQ(decoded->height, 1);
        EXPECT_EQ(decoded->pixels, image.pixels);
    }

    TEST(ImageDataTests, BrokenFileIsReported)
    {
        constexpr std::array Broken{std::byte{0x89}, std::byte{'P'}, std::byte{'N'}, std::byte{'G'}};

        EXPECT_FALSE(DecodeImage(Broken).has_value());
        EXPECT_FALSE(DecodeImage({}).has_value());
    }
}
