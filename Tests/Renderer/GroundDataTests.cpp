#include "Renderer/GroundData.h"

#include <gtest/gtest.h>

#include <filesystem>

namespace SmallCaliber::Renderer
{
    TEST(GroundDataTests, GroundOfTheGameIsCompressedForItsUse)
    {
        const auto ground = LoadGround(COMPRESSED_TEXTURES_DIRECTORY);
        ASSERT_TRUE(ground.has_value()) << ground.error();

        for (const GroundMaterialData* material : {&ground->meadow, &ground->dirt, &ground->sand})
        {
            // The alpha of the color holds the height, so it needs all four channels.
            EXPECT_EQ(material->color.format, TextureFormat::BC7);
            EXPECT_EQ(material->normals.format, TextureFormat::BC5);
            EXPECT_EQ(material->color.levels.size(), material->normals.levels.size());
        }
        EXPECT_EQ(ground->spots.format, TextureFormat::BC7);
    }

    TEST(GroundDataTests, MissingTextureIsNamed)
    {
        const auto ground = LoadGround(std::filesystem::path(COMPRESSED_TEXTURES_DIRECTORY) / "Nowhere");

        ASSERT_FALSE(ground.has_value());
        EXPECT_NE(ground.error().find("MeadowColor.dds"), std::string::npos) << ground.error();
    }
}
