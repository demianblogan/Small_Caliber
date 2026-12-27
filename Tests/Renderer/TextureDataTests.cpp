#include "Renderer/TextureData.h"

#include <gtest/gtest.h>

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <vector>

namespace SmallCaliber::Renderer
{
    namespace
    {
        constexpr std::size_t HeaderSize = 148;
        constexpr std::uint32_t FormatBC7 = 98;

        // The places of the numbers in a DDS file.
        constexpr std::size_t HeightOffset = 12;
        constexpr std::size_t WidthOffset = 16;
        constexpr std::size_t LevelCountOffset = 28;
        constexpr std::size_t FormatOffset = 128;

        void WriteNumber(std::vector<std::byte>& file, std::size_t offset, std::uint32_t number)
        {
            std::memcpy(file.data() + offset, &number, sizeof(number));
        }

        // 8 x 4 pixels: levels of 8 x 4, 4 x 2, 2 x 1 and 1 x 1 pixels, which take 2, 1, 1 and 1 blocks. Every byte is the
        // number of its block.
        std::vector<std::byte> CreateDDS()
        {
            std::vector<std::byte> file(HeaderSize);
            std::memcpy(file.data(), "DDS ", 4);
            std::memcpy(file.data() + 84, "DX10", 4);
            WriteNumber(file, HeightOffset, 4);
            WriteNumber(file, WidthOffset, 8);
            WriteNumber(file, LevelCountOffset, 4);
            WriteNumber(file, FormatOffset, FormatBC7);
            for (int block = 0; block < 5; ++block)
                file.insert(file.end(), 16, static_cast<std::byte>(block));

            return file;
        }
    }

    TEST(TextureDataTests, RowsOfCompressedTexturesAreRowsOfBlocks)
    {
        const TextureLayout plain = CalculateTextureLayout(TextureFormat::RGBA, 8, 5);
        EXPECT_EQ(plain.bytesPerRow, 32);
        EXPECT_EQ(plain.rowCount, 5);

        const TextureLayout compressed = CalculateTextureLayout(TextureFormat::BC7, 8, 5);
        EXPECT_EQ(compressed.bytesPerRow, 32);
        EXPECT_EQ(compressed.rowCount, 2);

        // The smallest levels take a whole block too.
        const TextureLayout pixel = CalculateTextureLayout(TextureFormat::BC5, 1, 1);
        EXPECT_EQ(pixel.bytesPerRow, 16);
        EXPECT_EQ(pixel.rowCount, 1);
    }

    TEST(TextureDataTests, LevelsOfDDSAreFound)
    {
        const auto texture = ParseDDS(CreateDDS());

        ASSERT_TRUE(texture.has_value()) << texture.error();
        EXPECT_EQ(texture->format, TextureFormat::BC7);
        ASSERT_EQ(texture->levels.size(), 4);
        EXPECT_EQ(texture->levels[0].width, 8);
        EXPECT_EQ(texture->levels[0].height, 4);
        EXPECT_EQ(texture->levels[0].bytes.size(), 32);
        EXPECT_EQ(texture->levels[1].bytes, std::vector(16, std::byte{2}));
        EXPECT_EQ(texture->levels[3].width, 1);
        EXPECT_EQ(texture->levels[3].height, 1);
        EXPECT_EQ(texture->levels[3].bytes, std::vector(16, std::byte{4}));
    }

    TEST(TextureDataTests, BrokenDDSIsReported)
    {
        EXPECT_FALSE(ParseDDS({}).has_value());

        std::vector<std::byte> tooShort = CreateDDS();
        tooShort.pop_back();
        EXPECT_FALSE(ParseDDS(tooShort).has_value());

        const auto change = [](std::size_t offset, std::uint32_t number)
        {
            std::vector<std::byte> file = CreateDDS();
            WriteNumber(file, offset, number);

            return file;
        };
        EXPECT_FALSE(ParseDDS(change(FormatOffset, 71)).has_value()); // BC1
        EXPECT_FALSE(ParseDDS(change(LevelCountOffset, 1)).has_value());
        EXPECT_FALSE(ParseDDS(change(WidthOffset, 0)).has_value());
        EXPECT_FALSE(ParseDDS(change(WidthOffset, 7)).has_value());
        EXPECT_FALSE(ParseDDS(change(WidthOffset, 0xFFFFFFFC)).has_value());
    }
}
