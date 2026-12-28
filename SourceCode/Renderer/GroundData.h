#pragma once

#include "Renderer/TextureData.h"

#include <glm/vec2.hpp>

#include <expected>
#include <filesystem>
#include <string>

namespace SmallCaliber::Renderer
{
    // What the ground can be made of. The alpha of the color is the height.
    struct GroundMaterialData
    {
        TextureData color;
        TextureData normals;
    };

    // The textures of the ground in ordinary memory. Tools/Textures/MakeGroundTextures.py describes what they hold.
    struct GroundData
    {
        GroundMaterialData meadow;
        GroundMaterialData dirt;
        GroundMaterialData sand;
        TextureData spots;

        // What lies where: red is dirt, green is sand, and where there is neither, the meadow grows. It is a rectangle around
        // the origin with this size in meters. See World::GroundMap.
        TextureData map;
        glm::vec2 mapSize{1.0f};
    };

    // Reads the compressed textures from the folder Textures next to the game. The map is left empty: it belongs to a level.
    [[nodiscard]] std::expected<GroundData, std::string> LoadGround(const std::filesystem::path& textureDirectory);
}
