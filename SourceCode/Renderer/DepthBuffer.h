#pragma once

#include "Platform/DisplayResolutions.h"
#include "Renderer/Device.h"

#include <expected>
#include <string>

namespace SmallCaliber::Renderer
{
    // Remembers for every pixel how far away the surface drawn there is. A surface behind it is then not drawn over it,
    // whatever the order of drawing.
    class DepthBuffer
    {
    public:
        static constexpr DXGI_FORMAT Format = DXGI_FORMAT_D32_FLOAT;

        // The farthest depth: it is reversed, see Camera.h.
        static constexpr float FarthestDepth = 0.0f;

        // The size must be the one of the picture that is drawn together with it.
        [[nodiscard]] static std::expected<DepthBuffer, std::string> Create(const Device& device, Platform::WindowSize size);

        // Where drawing commands find it: its depth stencil view.
        [[nodiscard]] D3D12_CPU_DESCRIPTOR_HANDLE GetView() const;

    private:
        DepthBuffer(Microsoft::WRL::ComPtr<D3D12MA::Allocation> texture,
                    Microsoft::WRL::ComPtr<ID3D12DescriptorHeap> viewHeap) noexcept;

        Microsoft::WRL::ComPtr<D3D12MA::Allocation> m_texture;
        Microsoft::WRL::ComPtr<ID3D12DescriptorHeap> m_viewHeap;
    };
}
