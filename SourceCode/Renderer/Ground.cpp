#include "Renderer/Ground.h"

#include <utility>

namespace SmallCaliber::Renderer
{
    std::expected<Ground, std::string> Ground::Create(ID3D12Device* device, ResourceUploader& uploader,
                                                      DescriptorHeap& descriptorHeap, const GroundData& data)
    {
        std::expected<Texture, std::string> color =
            Texture::Create(device, uploader, descriptorHeap, data.color, ColorSpace::sRGB, "Color of the ground");
        if (!color.has_value())
            return std::unexpected(color.error());

        std::expected<Texture, std::string> normals =
            Texture::Create(device, uploader, descriptorHeap, data.normals, ColorSpace::Linear, "Normals of the ground");
        if (!normals.has_value())
            return std::unexpected(normals.error());

        std::expected<Texture, std::string> spots =
            Texture::Create(device, uploader, descriptorHeap, data.spots, ColorSpace::Linear, "Spots of the ground");
        if (!spots.has_value())
            return std::unexpected(spots.error());

        return Ground(std::move(*color), std::move(*normals), std::move(*spots));
    }

    Ground::Ground(Texture color, Texture normals, Texture spots) noexcept
        : m_color(std::move(color))
        , m_normals(std::move(normals))
        , m_spots(std::move(spots))
    {}

    GroundConstants Ground::GetConstants(const glm::mat4& previousViewProjection) const noexcept
    {
        return GroundConstants{
            .previousViewProjection = previousViewProjection,
            .colorTexture = m_color.GetDescriptorIndex(),
            .normalTexture = m_normals.GetDescriptorIndex(),
            .spotTexture = m_spots.GetDescriptorIndex(),
        };
    }

    void Ground::Draw(ID3D12GraphicsCommandList* commandList)
    {
        constexpr UINT VertexCount = 6; // GroundVertexCount in the shader
        commandList->DrawInstanced(VertexCount, 1, 0, 0);
    }
}
