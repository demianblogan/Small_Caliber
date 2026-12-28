#include "Renderer/GroundData.h"

#include <utility>

namespace SmallCaliber::Renderer
{
    std::expected<GroundData, std::string> LoadGround(const std::filesystem::path& textureDirectory)
    {
        std::expected<TextureData, std::string> color = LoadDDS(textureDirectory / "MeadowColor.dds");
        if (!color.has_value())
            return std::unexpected(color.error());

        std::expected<TextureData, std::string> normals = LoadDDS(textureDirectory / "MeadowNormals.dds");
        if (!normals.has_value())
            return std::unexpected(normals.error());

        std::expected<TextureData, std::string> spots = LoadDDS(textureDirectory / "GroundSpots.dds");
        if (!spots.has_value())
            return std::unexpected(spots.error());

        return GroundData{.color = std::move(*color), .normals = std::move(*normals), .spots = std::move(*spots)};
    }
}
