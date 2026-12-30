#include "Renderer/Ground.h"

#include "Renderer/GraphicsPipeline.h"
#include "Renderer/GroundPieces.h"

#include <format>
#include <span>
#include <utility>
#include <vector>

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

        std::expected<Shape, std::string> shape = CreateShape(device, uploader, descriptorHeap, data.layout);
        if (!shape.has_value())
            return std::unexpected(shape.error());

        return Ground(std::move(*meadow), std::move(*dirt), std::move(*sand), std::move(*spots), std::move(*shape));
    }

    std::expected<Ground::Shape, std::string> Ground::CreateShape(ID3D12Device* device, ResourceUploader& uploader,
                                                                  DescriptorHeap& descriptorHeap, const GroundLayout& layout)
    {
        std::expected<Texture, std::string> map =
            Texture::Create(device, uploader, descriptorHeap, layout.map, ColorSpace::Linear, "Map of the ground");
        if (!map.has_value())
            return std::unexpected(map.error());

        GroundPieces found = FindGroundPieces(layout.map, layout.mapSize);
        std::vector<GroundPiece> all = found.flat;
        all.append_range(found.bed);
        std::expected<Microsoft::WRL::ComPtr<D3D12MA::Allocation>, std::string> buffer =
            uploader.CreateBuffer(std::as_bytes(std::span(all)), "Pieces of the ground");
        if (!buffer.has_value())
            return std::unexpected(buffer.error());

        return Shape{.map = std::move(*map),
                     .mapSize = layout.mapSize,
                     .pieces = std::move(*buffer),
                     .flatCount = static_cast<UINT>(found.flat.size()),
                     .bed = std::move(found.bed)};
    }

    void Ground::SetShape(Shape shape) noexcept
    {
        m_shape = std::move(shape);
    }

    std::expected<void, std::string> Ground::UpdateMap(ResourceUploader& uploader, const TextureData& part,
                                                       glm::ivec2 firstPixel)
    {
        return m_shape.map.Update(uploader, part, firstPixel);
    }

    glm::vec2 Ground::GetMapSize() const noexcept
    {
        return m_shape.mapSize;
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

    Ground::Ground(Material meadow, Material dirt, Material sand, Texture spots, Shape shape) noexcept
        : m_meadow(std::move(meadow))
        , m_dirt(std::move(dirt))
        , m_sand(std::move(sand))
        , m_spots(std::move(spots))
        , m_shape(std::move(shape))
    {}

    GroundConstants Ground::GetConstants(const glm::mat4& previousViewProjection, const WindState& wind,
                                         const WindState& previousWind, UINT trackTexture, bool isGrassVolumetric,
                                         UINT waterNoiseTexture) const noexcept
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
            .mapTexture = m_shape.map.GetDescriptorIndex(),
            .mapSize = m_shape.mapSize,
            .time = wind.time,
            .previousTime = previousWind.time,
            .largeGusts = wind.largeGusts,
            .smallGusts = wind.smallGusts,
            .previousLargeGusts = previousWind.largeGusts,
            .previousSmallGusts = previousWind.smallGusts,
            .trackTexture = trackTexture,
            .volumetricGrass = isGrassVolumetric ? 1.0f : 0.0f,
            .waterNoiseTexture = waterNoiseTexture,
        };
    }

    void Ground::SelectPieces(const glm::mat4& viewProjection)
    {
        m_seenBed = FindSeenPieces(m_shape.bed, VisibleSpace(viewProjection));
    }

    void Ground::Draw(ID3D12GraphicsCommandList* commandList) const
    {
        constexpr UINT VerticesPerCell = 6;

        const D3D12_GPU_VIRTUAL_ADDRESS address = m_shape.pieces->GetResource()->GetGPUVirtualAddress();
        GraphicsPipeline::SetInstances(commandList, address);
        commandList->DrawInstanced(VerticesPerCell, m_shape.flatCount, 0, 0);

        // The shader counts the instances from 0 in every draw.
        for (const GroundPieceRange& range : m_seenBed)
        {
            GraphicsPipeline::SetInstances(commandList, address + (m_shape.flatCount + range.first) * sizeof(GroundPiece));
            commandList->DrawInstanced(VerticesPerCell * BedCellsPerSide * BedCellsPerSide, range.count, 0, 0);
        }
    }
}
