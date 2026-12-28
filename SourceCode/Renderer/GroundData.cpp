#include "Renderer/GroundData.h"

#include <array>
#include <utility>

namespace SmallCaliber::Renderer
{
    std::expected<GroundData, std::string> LoadGround(const std::filesystem::path& textureDirectory)
    {
        GroundData ground;
        const std::array files{
            std::pair("MeadowColor.dds", &ground.meadow.color), std::pair("MeadowNormals.dds", &ground.meadow.normals),
            std::pair("DirtColor.dds", &ground.dirt.color),     std::pair("DirtNormals.dds", &ground.dirt.normals),
            std::pair("SandColor.dds", &ground.sand.color),     std::pair("SandNormals.dds", &ground.sand.normals),
            std::pair("GroundSpots.dds", &ground.spots),
        };
        for (const auto& [name, target] : files)
        {
            std::expected<TextureData, std::string> texture = LoadDDS(textureDirectory / name);
            if (!texture.has_value())
                return std::unexpected(texture.error());

            *target = std::move(*texture);
        }

        return ground;
    }
}
