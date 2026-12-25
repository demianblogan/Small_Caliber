#include "Renderer/Texture.h"

#include <utility>
#include <vector>

namespace SmallCaliber::Renderer
{
    using Microsoft::WRL::ComPtr;

    std::expected<Texture, std::string> Texture::Create(ID3D12Device* device, ResourceUploader& uploader,
                                                        DescriptorHeap& descriptorHeap, ImageData image, ColorSpace colorSpace,
                                                        std::string_view name)
    {
        // With the sRGB format the card turns colors into linear numbers while it reads them.
        const DXGI_FORMAT format =
            colorSpace == ColorSpace::sRGB ? DXGI_FORMAT_R8G8B8A8_UNORM_SRGB : DXGI_FORMAT_R8G8B8A8_UNORM;
        const std::vector<ImageData> mipLevels = CreateMipLevels(std::move(image), colorSpace);
        std::expected<ComPtr<D3D12MA::Allocation>, std::string> texture = uploader.CreateTexture(mipLevels, format, name);
        if (!texture.has_value())
            return std::unexpected(texture.error());

        const UINT descriptorIndex = descriptorHeap.Allocate();
        // Without a description the view shows the whole texture in its own format.
        device->CreateShaderResourceView((*texture)->GetResource(), nullptr, descriptorHeap.GetCPUHandle(descriptorIndex));

        return Texture(std::move(*texture), descriptorHeap, descriptorIndex);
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
