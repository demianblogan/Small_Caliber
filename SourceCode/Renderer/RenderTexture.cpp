#include "Renderer/RenderTexture.h"

#include "Renderer/DirectXError.h"

#include <directx/d3dx12_core.h>

#include <cassert>
#include <format>
#include <utility>

namespace SmallCaliber::Renderer
{
    using Microsoft::WRL::ComPtr;

    namespace
    {
        // Depth is reversed, see Camera.h.
        constexpr float FarthestDepth = 0.0f;

        bool IsDepth(const RenderTextureDescription& description)
        {
            return description.format == RenderTexture::DepthFormat || description.format == RenderTexture::SmallDepthFormat;
        }

        // Shaders see depth as an ordinary number. Only a texture without a fixed type can be seen in both ways, so there are
        // three formats for the same content.
        struct DepthInputFormats
        {
            DXGI_FORMAT resource = DXGI_FORMAT_UNKNOWN;
            DXGI_FORMAT view = DXGI_FORMAT_UNKNOWN;
        };

        DepthInputFormats GetDepthInputFormats(DXGI_FORMAT depthFormat)
        {
            if (depthFormat == RenderTexture::SmallDepthFormat)
                return DepthInputFormats{.resource = DXGI_FORMAT_R16_TYPELESS, .view = DXGI_FORMAT_R16_UNORM};

            return DepthInputFormats{.resource = DXGI_FORMAT_R32_TYPELESS, .view = DXGI_FORMAT_R32_FLOAT};
        }
    }

    std::expected<RenderTexture, std::string> RenderTexture::Create(const Device& device, DescriptorHeap& descriptorHeap,
                                                                    const RenderTextureDescription& description,
                                                                    std::string_view name)
    {
        const bool isDepth = IsDepth(description);

        D3D12_RESOURCE_FLAGS flags =
            isDepth ? D3D12_RESOURCE_FLAG_ALLOW_DEPTH_STENCIL : D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET;
        if (isDepth && !description.isShaderInput)
            flags |= D3D12_RESOURCE_FLAG_DENY_SHADER_RESOURCE;
        if (description.isComputeOutput)
            flags |= D3D12_RESOURCE_FLAG_ALLOW_UNORDERED_ACCESS;

        const DXGI_FORMAT resourceFormat =
            isDepth && description.isShaderInput ? GetDepthInputFormats(description.format).resource : description.format;

        // One mip level, no multisampling.
        const CD3DX12_RESOURCE_DESC resourceDescription =
            CD3DX12_RESOURCE_DESC::Tex2D(resourceFormat, static_cast<UINT64>(description.size.width),
                                         static_cast<UINT>(description.size.height), 1, 1, 1, 0, flags);

        // Clearing to a value that was named in advance is much faster.
        const CD3DX12_CLEAR_VALUE clearValue = isDepth
                                                   ? CD3DX12_CLEAR_VALUE(description.format, FarthestDepth, 0)
                                                   : CD3DX12_CLEAR_VALUE(description.format, description.clearColor.data());
        const D3D12MA::CALLOCATION_DESC allocationDescription(D3D12_HEAP_TYPE_DEFAULT);
        const D3D12_RESOURCE_STATES firstState = GetResourceState(GetFirstUsage(description));

        ComPtr<D3D12MA::Allocation> texture;
        HRESULT result = device.GetAllocator()->CreateResource(&allocationDescription, &resourceDescription, firstState,
                                                               &clearValue, &texture, IID_NULL, nullptr);
        if (FAILED(result))
            return std::unexpected(std::format("{} for {}", DescribeFailure("CreateResource", result), name));

        const D3D12_DESCRIPTOR_HEAP_DESC heapDescription{
            .Type = isDepth ? D3D12_DESCRIPTOR_HEAP_TYPE_DSV : D3D12_DESCRIPTOR_HEAP_TYPE_RTV,
            .NumDescriptors = 1,
        };
        ComPtr<ID3D12DescriptorHeap> targetHeap;
        result = device.GetDevice()->CreateDescriptorHeap(&heapDescription, IID_PPV_ARGS(&targetHeap));
        if (FAILED(result))
            return std::unexpected(std::format("{} for {}", DescribeFailure("CreateDescriptorHeap", result), name));

        // The names are ASCII, so every letter can be widened by itself.
        const std::wstring wideName(name.begin(), name.end());
        texture->GetResource()->SetName(wideName.c_str());
        targetHeap->SetName(std::format(L"Target view of {}", wideName).c_str());

        RenderTexture object(std::move(texture), std::move(targetHeap), description);

        if (isDepth)
        {
            const D3D12_DEPTH_STENCIL_VIEW_DESC viewDescription{
                .Format = description.format,
                .ViewDimension = D3D12_DSV_DIMENSION_TEXTURE2D,
            };
            device.GetDevice()->CreateDepthStencilView(object.GetResource(), &viewDescription, object.GetTarget());
        }
        else
        {
            // Without a description a view shows the whole texture in its own format.
            device.GetDevice()->CreateRenderTargetView(object.GetResource(), nullptr, object.GetTarget());
        }

        if (!description.isShaderInput)
            return object;

        const D3D12_SHADER_RESOURCE_VIEW_DESC viewDescription{
            .Format = isDepth ? GetDepthInputFormats(description.format).view : description.format,
            .ViewDimension = D3D12_SRV_DIMENSION_TEXTURE2D,
            .Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING,
            .Texture2D = {.MipLevels = 1},
        };
        object.m_descriptorHeap = &descriptorHeap;
        object.m_descriptorIndex = descriptorHeap.Allocate();
        device.GetDevice()->CreateShaderResourceView(object.GetResource(), &viewDescription,
                                                     descriptorHeap.GetCPUHandle(object.m_descriptorIndex));

        return object;
    }

    RenderTexture::RenderTexture(ComPtr<D3D12MA::Allocation> texture, ComPtr<ID3D12DescriptorHeap> targetHeap,
                                 const RenderTextureDescription& description) noexcept
        : m_texture(std::move(texture))
        , m_targetHeap(std::move(targetHeap))
        , m_description(description)
    {}

    RenderTexture::RenderTexture(RenderTexture&& other) noexcept
        : m_texture(std::move(other.m_texture))
        , m_targetHeap(std::move(other.m_targetHeap))
        , m_description(other.m_description)
        , m_descriptorHeap(std::exchange(other.m_descriptorHeap, nullptr))
        , m_descriptorIndex(other.m_descriptorIndex)
    {}

    RenderTexture& RenderTexture::operator=(RenderTexture&& other) noexcept
    {
        // The old content goes into the other object and is released there.
        std::swap(m_texture, other.m_texture);
        std::swap(m_targetHeap, other.m_targetHeap);
        std::swap(m_description, other.m_description);
        std::swap(m_descriptorHeap, other.m_descriptorHeap);
        std::swap(m_descriptorIndex, other.m_descriptorIndex);

        return *this;
    }

    RenderTexture::~RenderTexture()
    {
        if (m_descriptorHeap != nullptr)
            m_descriptorHeap->Free(m_descriptorIndex);
    }

    ID3D12Resource* RenderTexture::GetResource() const
    {
        return m_texture->GetResource();
    }

    D3D12_CPU_DESCRIPTOR_HANDLE RenderTexture::GetTarget() const
    {
        return m_targetHeap->GetCPUDescriptorHandleForHeapStart();
    }

    UINT RenderTexture::GetDescriptorIndex() const
    {
        assert(m_descriptorHeap != nullptr);

        return m_descriptorIndex;
    }

    void RenderTexture::Clear(ID3D12GraphicsCommandList* commandList) const
    {
        if (IsDepth(m_description))
            commandList->ClearDepthStencilView(GetTarget(), D3D12_CLEAR_FLAG_DEPTH, FarthestDepth, 0, 0, nullptr);
        else
            commandList->ClearRenderTargetView(GetTarget(), m_description.clearColor.data(), 0, nullptr);
    }

    TextureUsage RenderTexture::GetFirstUsage(const RenderTextureDescription& description)
    {
        return IsDepth(description) ? TextureUsage::DepthTarget : TextureUsage::ColorTarget;
    }
}
