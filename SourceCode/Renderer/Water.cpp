#include "Renderer/Water.h"

#include "Renderer/GraphicsPipeline.h"
#include "Renderer/ImageData.h"
#include "Renderer/TextureData.h"

#include <cassert>
#include <cstddef>
#include <random>
#include <utility>

namespace SmallCaliber::Renderer
{
    using Microsoft::WRL::ComPtr;

    namespace
    {
        // Random numbers without any order. The shader makes soft hills out of them.
        TextureData CreateNoise()
        {
            constexpr int Side = 256; // The same number is in Water.hlsl
            constexpr std::size_t BytesPerPixel = 4;

            ImageData image{.width = Side, .height = Side, .pixels = {}};
            image.pixels.resize(std::size_t{Side} * Side * BytesPerPixel);
            std::mt19937 generator(1); // Always the same water
            for (std::byte& value : image.pixels)
                value = static_cast<std::byte>(generator() & 0xFF);

            return CreateTextureData(std::move(image), ColorSpace::Linear);
        }
    }

    std::expected<Water, std::string> Water::Create(ID3D12Device* device, ResourceUploader& uploader,
                                                    DescriptorHeap& descriptorHeap, std::span<const WaterStream> streams)
    {
        const WaterRows data = CreateWaterRows(streams);
        assert(data.segmentCount > 0);

        std::expected<ComPtr<D3D12MA::Allocation>, std::string> rows =
            uploader.CreateBuffer(std::as_bytes(std::span(data.rows)), "Streams of the water");
        if (!rows.has_value())
            return std::unexpected(rows.error());

        std::expected<Texture, std::string> noise =
            Texture::Create(device, uploader, descriptorHeap, CreateNoise(), ColorSpace::Linear, "Noise of the water");
        if (!noise.has_value())
            return std::unexpected(noise.error());

        return Water(std::move(*rows), static_cast<UINT>(data.segmentCount), std::move(*noise));
    }

    Water::Water(ComPtr<D3D12MA::Allocation> rows, UINT segmentCount, Texture noise) noexcept
        : m_rows(std::move(rows))
        , m_segmentCount(segmentCount)
        , m_noise(std::move(noise))
    {}

    UINT Water::GetNoiseTexture() const noexcept
    {
        return m_noise.GetDescriptorIndex();
    }

    void Water::Draw(ID3D12GraphicsCommandList* commandList) const
    {
        constexpr UINT VertexCount = 6; // Two triangles for a segment
        GraphicsPipeline::SetInstances(commandList, m_rows->GetResource()->GetGPUVirtualAddress());
        commandList->DrawInstanced(VertexCount, m_segmentCount, 0, 0);
    }
}
