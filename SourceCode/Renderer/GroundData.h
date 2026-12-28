#pragma once

#include "Renderer/TextureData.h"

#include <expected>
#include <filesystem>
#include <string>

namespace SmallCaliber::Renderer
{
    // The textures of the ground in ordinary memory. Tools/Textures/MakeGroundTextures.py describes what they hold.
    struct GroundData
    {
        TextureData color;
        TextureData normals;
        TextureData spots;
    };

    // Reads the compressed textures from the folder Textures next to the game.
    [[nodiscard]] std::expected<GroundData, std::string> LoadGround(const std::filesystem::path& textureDirectory);
}
