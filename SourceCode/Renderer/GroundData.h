#pragma once

#include "Renderer/TextureData.h"
#include "Renderer/WaterData.h"

#include <glm/vec2.hpp>

#include <expected>
#include <filesystem>
#include <string>
#include <vector>

namespace SmallCaliber::Renderer
{
    // How deep the ground is dug out where the blue of its map is 255, in meters. The same number is in GroundShape.hlsli.
    constexpr float MaxGroundDepth = 1.275f;

    // What the ground can be made of. The alpha of the color is the height.
    struct GroundMaterialData
    {
        TextureData color;
        TextureData normals;
    };

    // What lies where on a level.
    struct GroundLayout
    {
        // Red is dirt, green is sand, and where there is neither, the meadow grows. Blue is how deep the ground is dug out.
        // Alpha is the share of the meadow that is a field after the harvest. It is a rectangle around the origin with this
        // size in meters. See World::GroundMap.
        TextureData map;
        glm::vec2 mapSize{1.0f};

        std::vector<WaterStream> streams; // May be empty
    };

    // The ground in ordinary memory. Tools/Textures/MakeGroundTextures.py describes what the textures hold.
    struct GroundData
    {
        GroundMaterialData meadow;
        GroundMaterialData dirt;
        GroundMaterialData sand;
        TextureData spots;
        GroundLayout layout;
    };

    // Reads the compressed textures from the folder Textures next to the game. The layout is left empty: it belongs to a
    // level.
    [[nodiscard]] std::expected<GroundData, std::string> LoadGround(const std::filesystem::path& textureDirectory);
}
