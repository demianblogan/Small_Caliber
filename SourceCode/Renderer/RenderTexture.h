#pragma once

#include "Platform/DisplayResolutions.h"
#include "Renderer/DescriptorHeap.h"
#include "Renderer/Device.h"
#include "Renderer/TextureTransitions.h"

#include <array>
#include <expected>
#include <string>
#include <string_view>

namespace SmallCaliber::Renderer
{
    struct RenderTextureDescription
    {
        Platform::WindowSize size;

        // With DepthFormat it is a depth buffer: it remembers for every pixel how far away the surface drawn there is, so
        // that a surface behind it is not drawn over it.
        DXGI_FORMAT format = DXGI_FORMAT_UNKNOWN;

        // What is in it before the drawing, in linear numbers. A depth buffer starts with the farthest depth instead.
        std::array<float, 4> clearColor{};

        bool operator==(const RenderTextureDescription&) const = default;
    };

    // A texture that the video card fills itself while it draws a frame.
    class RenderTexture
    {
    public:
        static constexpr DXGI_FORMAT DepthFormat = DXGI_FORMAT_D32_FLOAT;

        // The descriptor heap must stay where it is and live longer. The name (ASCII) is shown in messages of the debug
        // layer and in RenderDoc.
        [[nodiscard]] static std::expected<RenderTexture, std::string> Create(const Device& device,
                                                                              DescriptorHeap& descriptorHeap,
                                                                              const RenderTextureDescription& description,
                                                                              std::string_view name);

        RenderTexture(const RenderTexture&) = delete;
        RenderTexture& operator=(const RenderTexture&) = delete;

        RenderTexture(RenderTexture&& other) noexcept;
        RenderTexture& operator=(RenderTexture&& other) noexcept;

        // The video card must be done with the texture.
        ~RenderTexture();

        [[nodiscard]] ID3D12Resource* GetResource() const;

        // Where drawing commands find it: its render target view or its depth stencil view.
        [[nodiscard]] D3D12_CPU_DESCRIPTOR_HANDLE GetTarget() const;

        // Where shaders find it in the descriptor heap. Not for a depth buffer.
        [[nodiscard]] UINT GetDescriptorIndex() const;

        // Fills it with the color or the depth of the beginning. It must be in use as a target.
        void Clear(ID3D12GraphicsCommandList* commandList) const;

        // How a new texture is used at first.
        [[nodiscard]] static TextureUsage GetFirstUsage(const RenderTextureDescription& description);

    private:
        RenderTexture(Microsoft::WRL::ComPtr<D3D12MA::Allocation> texture,
                      Microsoft::WRL::ComPtr<ID3D12DescriptorHeap> targetHeap,
                      const RenderTextureDescription& description) noexcept;

        Microsoft::WRL::ComPtr<D3D12MA::Allocation> m_texture;
        Microsoft::WRL::ComPtr<ID3D12DescriptorHeap> m_targetHeap;
        RenderTextureDescription m_description;
        DescriptorHeap* m_descriptorHeap = nullptr; // Stays empty if shaders cannot read the texture
        UINT m_descriptorIndex = 0;
    };
}
