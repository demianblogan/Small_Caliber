#include "Renderer/DepthBuffer.h"

#include "Renderer/DirectXError.h"

#include <directx/d3dx12_core.h>

#include <utility>

namespace SmallCaliber::Renderer
{
    using Microsoft::WRL::ComPtr;

    std::expected<DepthBuffer, std::string> DepthBuffer::Create(const Device& device, Platform::WindowSize size)
    {
        // One mip level, no multisampling. Shaders do not read it, which lets the card store it in a faster way.
        const CD3DX12_RESOURCE_DESC description =
            CD3DX12_RESOURCE_DESC::Tex2D(Format, static_cast<UINT64>(size.width), static_cast<UINT>(size.height), 1, 1, 1, 0,
                                         D3D12_RESOURCE_FLAG_ALLOW_DEPTH_STENCIL | D3D12_RESOURCE_FLAG_DENY_SHADER_RESOURCE);

        // Clearing to a value that was named in advance is much faster.
        const CD3DX12_CLEAR_VALUE clearValue(Format, FarthestDepth, 0);
        const D3D12MA::CALLOCATION_DESC allocationDescription(D3D12_HEAP_TYPE_DEFAULT);

        ComPtr<D3D12MA::Allocation> texture;
        HRESULT result = device.GetAllocator()->CreateResource(
            &allocationDescription, &description, D3D12_RESOURCE_STATE_DEPTH_WRITE, &clearValue, &texture, IID_NULL, nullptr);
        if (FAILED(result))
            return std::unexpected(DescribeFailure("CreateResource for the depth buffer", result));

        const D3D12_DESCRIPTOR_HEAP_DESC heapDescription{.Type = D3D12_DESCRIPTOR_HEAP_TYPE_DSV, .NumDescriptors = 1};
        ComPtr<ID3D12DescriptorHeap> viewHeap;
        result = device.GetDevice()->CreateDescriptorHeap(&heapDescription, IID_PPV_ARGS(&viewHeap));
        if (FAILED(result))
            return std::unexpected(DescribeFailure("CreateDescriptorHeap", result));

        texture->GetResource()->SetName(L"Depth buffer");
        viewHeap->SetName(L"View of the depth buffer");
        device.GetDevice()->CreateDepthStencilView(texture->GetResource(), nullptr,
                                                   viewHeap->GetCPUDescriptorHandleForHeapStart());

        return DepthBuffer(std::move(texture), std::move(viewHeap));
    }

    DepthBuffer::DepthBuffer(ComPtr<D3D12MA::Allocation> texture, ComPtr<ID3D12DescriptorHeap> viewHeap) noexcept
        : m_texture(std::move(texture))
        , m_viewHeap(std::move(viewHeap))
    {}

    D3D12_CPU_DESCRIPTOR_HANDLE DepthBuffer::GetView() const
    {
        return m_viewHeap->GetCPUDescriptorHandleForHeapStart();
    }
}
