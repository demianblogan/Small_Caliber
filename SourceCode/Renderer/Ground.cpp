#include "Renderer/Ground.h"

#include <format>
#include <utility>

namespace SmallCaliber::Renderer
{
    std::expected<Ground, std::string> Ground::Create(ID3D12Device* device, ResourceUploader& uploader,
                                                      DescriptorHeap& descriptorHeap, const GroundData& data)
    {
        std::expected<Material, std::string> meadow = CreateMaterial(device, uploader, descriptorHeap, data.meadow, "Meadow");
        if (!meadow.has_value())
            return std::unexpected(meadow.error());

        std::expected<Material, std::string> dirt = CreateMaterial(device, uploader, descriptorHeap, data.dirt, "Dirt");
        if (!dirt.has_value())
            return std::unexpected(dirt.error());

        std::expected<Material, std::string> sand = CreateMaterial(device, uploader, descriptorHeap, data.sand, "Sand");
        if (!sand.has_value())
            return std::unexpected(sand.error());

        std::expected<Texture, std::string> spots =
            Texture::Create(device, uploader, descriptorHeap, data.spots, ColorSpace::Linear, "Spots of the ground");
        if (!spots.has_value())
            return std::unexpected(spots.error());

        std::expected<Texture, std::string> map =
            Texture::Create(device, uploader, descriptorHeap, data.map, ColorSpace::Linear, "Map of the ground");
        if (!map.has_value())
            return std::unexpected(map.error());

        return Ground(std::move(*meadow), std::move(*dirt), std::move(*sand), std::move(*spots), std::move(*map),
                      data.mapSize);
    }

    std::expected<Ground::Material, std::string> Ground::CreateMaterial(ID3D12Device* device, ResourceUploader& uploader,
                                                                        DescriptorHeap& descriptorHeap,
                                                                        const GroundMaterialData& data, std::string_view name)
    {
        std::expected<Texture, std::string> color =
            Texture::Create(device, uploader, descriptorHeap, data.color, ColorSpace::sRGB, std::format("{}: color", name));
        if (!color.has_value())
            return std::unexpected(color.error());

        std::expected<Texture, std::string> normals = Texture::Create(device, uploader, descriptorHeap, data.normals,
                                                                      ColorSpace::Linear, std::format("{}: normals", name));
        if (!normals.has_value())
            return std::unexpected(normals.error());

        return Material{.color = std::move(*color), .normals = std::move(*normals)};
    }

    Ground::Ground(Material meadow, Material dirt, Material sand, Texture spots, Texture map, glm::vec2 mapSize) noexcept
        : m_meadow(std::move(meadow))
        , m_dirt(std::move(dirt))
        , m_sand(std::move(sand))
        , m_spots(std::move(spots))
        , m_map(std::move(map))
        , m_mapSize(mapSize)
    {}

    GroundConstants Ground::GetConstants(const glm::mat4& previousViewProjection, const WindState& wind,
                                         const WindState& previousWind, UINT trackTexture,
                                         bool isGrassVolumetric) const noexcept
    {
        return GroundConstants{
            .previousViewProjection = previousViewProjection,
            .meadowColorTexture = m_meadow.color.GetDescriptorIndex(),
            .meadowNormalTexture = m_meadow.normals.GetDescriptorIndex(),
            .dirtColorTexture = m_dirt.color.GetDescriptorIndex(),
            .dirtNormalTexture = m_dirt.normals.GetDescriptorIndex(),
            .sandColorTexture = m_sand.color.GetDescriptorIndex(),
            .sandNormalTexture = m_sand.normals.GetDescriptorIndex(),
            .spotTexture = m_spots.GetDescriptorIndex(),
            .mapTexture = m_map.GetDescriptorIndex(),
            .mapSize = m_mapSize,
            .time = wind.time,
            .previousTime = previousWind.time,
            .largeGusts = wind.largeGusts,
            .smallGusts = wind.smallGusts,
            .previousLargeGusts = previousWind.largeGusts,
            .previousSmallGusts = previousWind.smallGusts,
            .trackTexture = trackTexture,
            .volumetricGrass = isGrassVolumetric ? 1.0f : 0.0f,
        };
    }

    void Ground::Draw(ID3D12GraphicsCommandList* commandList)
    {
        constexpr UINT VertexCount = 6; // GroundVertexCount in the shader
        commandList->DrawInstanced(VertexCount, 1, 0, 0);
    }
}
