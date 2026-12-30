#pragma once

#include "Renderer/DescriptorHeap.h"
#include "Renderer/Device.h"
#include "Renderer/ResourceUploader.h"
#include "Renderer/TextureData.h"

#include <glm/vec2.hpp>

#include <expected>
#include <string>
#include <string_view>

namespace SmallCaliber::Renderer
{
    // A picture in the memory of the video card, with all its mip levels. Shaders find it by its index in the descriptor
    // heap.
    class Texture
    {
    public:
        // The texture may be used after Finish() of the uploader. The descriptor heap must stay where it is and live longer.
        [[nodiscard]] static std::expected<Texture, std::string> Create(ID3D12Device* device, ResourceUploader& uploader,
                                                                        DescriptorHeap& descriptorHeap,
                                                                        const TextureData& data, ColorSpace colorSpace,
                                                                        std::string_view name);

        // Replaces a rectangle of an uncompressed texture, also after Finish(). Of the mip levels only those are changed where
        // the first pixel falls on a whole one.
        [[nodiscard]] std::expected<void, std::string> Update(ResourceUploader& uploader, const TextureData& part,
                                                              glm::ivec2 firstPixel);

        Texture(const Texture&) = delete;
        Texture& operator=(const Texture&) = delete;

        Texture(Texture&& other) noexcept;
        Texture& operator=(Texture&& other) noexcept;

        // The video card must be done with the texture.
        ~Texture();

        [[nodiscard]] UINT GetDescriptorIndex() const noexcept;

    private:
        Texture(Microsoft::WRL::ComPtr<D3D12MA::Allocation> texture, DescriptorHeap& descriptorHeap,
                UINT descriptorIndex) noexcept;

        Microsoft::WRL::ComPtr<D3D12MA::Allocation> m_texture;
        DescriptorHeap* m_descriptorHeap; // Empty after a move
        UINT m_descriptorIndex;
    };
}
