#include "Renderer/GroundData.h"

#include <gtest/gtest.h>

#include <filesystem>

namespace SmallCaliber::Renderer
{
    TEST(GroundDataTests, GroundOfTheGameIsCompressedForItsUse)
    {
        const auto ground = LoadGround(COMPRESSED_TEXTURES_DIRECTORY);
        ASSERT_TRUE(ground.has_value()) << ground.error();

        // The alpha of the color holds the height, so it needs all four channels.
        EXPECT_EQ(ground->color.format, TextureFormat::BC7);
        EXPECT_EQ(ground->normals.format, TextureFormat::BC5);
        EXPECT_EQ(ground->spots.format, TextureFormat::BC7);
        EXPECT_EQ(ground->color.levels.size(), ground->normals.levels.size());
    }

    TEST(GroundDataTests, MissingTextureIsNamed)
    {
        const auto ground = LoadGround(std::filesystem::path(COMPRESSED_TEXTURES_DIRECTORY) / "Nowhere");

        ASSERT_FALSE(ground.has_value());
        EXPECT_NE(ground.error().find("MeadowColor.dds"), std::string::npos) << ground.error();
    }
}
