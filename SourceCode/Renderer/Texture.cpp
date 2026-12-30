#include "Renderer/Texture.h"

#include <utility>

namespace SmallCaliber::Renderer
{
    using Microsoft::WRL::ComPtr;

    namespace
    {
        // With an sRGB format the card turns colors into linear numbers while it reads them.
        DXGI_FORMAT ConvertToDXGI(TextureFormat format, ColorSpace colorSpace) noexcept
        {
            const bool isSRGB = colorSpace == ColorSpace::sRGB;
            switch (format)
            {
                case TextureFormat::RGBA:
                    return isSRGB ? DXGI_FORMAT_R8G8B8A8_UNORM_SRGB : DXGI_FORMAT_R8G8B8A8_UNORM;
                case TextureFormat::BC5:
                    return DXGI_FORMAT_BC5_UNORM; // Only for data
                case TextureFormat::BC7:
                    return isSRGB ? DXGI_FORMAT_BC7_UNORM_SRGB : DXGI_FORMAT_BC7_UNORM;
            }

            std::unreachable();
        }
    }

    std::expected<Texture, std::string> Texture::Create(ID3D12Device* device, ResourceUploader& uploader,
                                                        DescriptorHeap& descriptorHeap, const TextureData& data,
                                                        ColorSpace colorSpace, std::string_view name)
    {
        std::expected<ComPtr<D3D12MA::Allocation>, std::string> texture =
            uploader.CreateTexture(data, ConvertToDXGI(data.format, colorSpace), name);
        if (!texture.has_value())
            return std::unexpected(texture.error());

        const UINT descriptorIndex = descriptorHeap.Allocate();
        // Without a description the view shows the whole texture in its own format.
        device->CreateShaderResourceView((*texture)->GetResource(), nullptr, descriptorHeap.GetCPUHandle(descriptorIndex));

        return Texture(std::move(*texture), descriptorHeap, descriptorIndex);
    }

    std::expected<void, std::string> Texture::Update(ResourceUploader& uploader, const TextureData& part,
                                                     glm::ivec2 firstPixel)
    {
        return uploader.UpdateTexture(m_texture->GetResource(), part, firstPixel);
    }

    Texture::Texture(ComPtr<D3D12MA::Allocation> texture, DescriptorHeap& descriptorHeap, UINT descriptorIndex) noexcept
        : m_texture(std::move(texture))
        , m_descriptorHeap(&descriptorHeap)
        , m_descriptorIndex(descriptorIndex)
    {}

    Texture::Texture(Texture&& other) noexcept
        : m_texture(std::move(other.m_texture))
        , m_descriptorHeap(std::exchange(other.m_descriptorHeap, nullptr))
        , m_descriptorIndex(other.m_descriptorIndex)
    {}

    Texture& Texture::operator=(Texture&& other) noexcept
    {
        // The old content goes into the other object and is released there.
        std::swap(m_texture, other.m_texture);
        std::swap(m_descriptorHeap, other.m_descriptorHeap);
        std::swap(m_descriptorIndex, other.m_descriptorIndex);

        return *this;
    }

    Texture::~Texture()
    {
        if (m_descriptorHeap != nullptr)
            m_descriptorHeap->Free(m_descriptorIndex);
    }

    UINT Texture::GetDescriptorIndex() const noexcept
    {
        return m_descriptorIndex;
    }
}
