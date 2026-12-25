#include "Renderer/SwapChain.h"

#include "Core/Logging/Log.h"
#include "Renderer/DirectXError.h"

#include <directx/d3dx12_root_signature.h>

#include <format>
#include <utility>

namespace SmallCaliber::Renderer
{
    using namespace Core;
    using Microsoft::WRL::ComPtr;

    namespace
    {
        // How many finished frames may wait for the screen. Fewer make the game react faster; two let the processor and
        // the video card work at the same time.
        constexpr UINT MaxFrameLatency = 2;

        // Whether a picture may be shown in the middle of a refresh. Old monitors and drivers cannot do that.
        bool IsTearingSupported(IDXGIFactory6* factory)
        {
            BOOL isSupported = FALSE;
            const HRESULT result =
                factory->CheckFeatureSupport(DXGI_FEATURE_PRESENT_ALLOW_TEARING, &isSupported, sizeof(isSupported));

            return SUCCEEDED(result) && isSupported != FALSE;
        }
    }

    std::expected<SwapChain, std::string> SwapChain::Create(IDXGIFactory6* factory, ID3D12Device* device,
                                                            ID3D12CommandQueue* queue, HWND window, Platform::WindowSize size)
    {
        // The first one is for WaitUntilReady().
        UINT flags = DXGI_SWAP_CHAIN_FLAG_FRAME_LATENCY_WAITABLE_OBJECT;
        if (IsTearingSupported(factory))
            flags |= DXGI_SWAP_CHAIN_FLAG_ALLOW_TEARING;
        else
            Log::Write(LogCategory::Renderer, LogLevel::Info, "Without V-Sync the pictures still wait for Windows");

        const DXGI_SWAP_CHAIN_DESC1 description{
            .Width = static_cast<UINT>(size.width),
            .Height = static_cast<UINT>(size.height),
            .Format = InterfaceTargetFormat, // sRGB is allowed only for the views
            .SampleDesc = {.Count = 1, .Quality = 0},
            .BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT,
            .BufferCount = BufferCount,
            .Scaling = DXGI_SCALING_STRETCH, // A smaller picture fills the window
            // The only kind that Direct3D 12 allows: Windows shows the picture itself and does not copy it. DISCARD: what
            // is left in a picture after it was shown is not needed.
            .SwapEffect = DXGI_SWAP_EFFECT_FLIP_DISCARD,
            .AlphaMode = DXGI_ALPHA_MODE_IGNORE,
            .Flags = flags,
        };

        ComPtr<IDXGISwapChain1> baseSwapChain;
        HRESULT result = factory->CreateSwapChainForHwnd(queue, window, &description, nullptr, nullptr, &baseSwapChain);
        if (FAILED(result))
            return std::unexpected(DescribeFailure("CreateSwapChainForHwnd", result));

        // By default DXGI reacts to Alt+Enter as well and changes the video mode. Platform::Window does it in our way.
        result = factory->MakeWindowAssociation(window, DXGI_MWA_NO_ALT_ENTER | DXGI_MWA_NO_WINDOW_CHANGES);
        if (FAILED(result))
            Log::Write(LogCategory::Renderer, LogLevel::Warning, "{}", DescribeFailure("MakeWindowAssociation", result));

        ComPtr<IDXGISwapChain4> swapChain;
        result = baseSwapChain.As(&swapChain);
        if (FAILED(result))
            return std::unexpected(DescribeFailure("QueryInterface(IDXGISwapChain4)", result));

        result = swapChain->SetMaximumFrameLatency(MaxFrameLatency);
        if (FAILED(result))
            return std::unexpected(DescribeFailure("SetMaximumFrameLatency", result));

        SwapChain object(swapChain, swapChain->GetFrameLatencyWaitableObject(), flags, size);
        if (const auto created = object.CreateRenderTargetHeap(device); !created.has_value())
            return std::unexpected(created.error());

        if (const auto created = object.CreateRenderTargets(device); !created.has_value())
            return std::unexpected(created.error());

        return object;
    }

    SwapChain::SwapChain(ComPtr<IDXGISwapChain4> swapChain, HANDLE readyEvent, UINT flags, Platform::WindowSize size) noexcept
        : m_swapChain(std::move(swapChain))
        , m_readyEvent(readyEvent)
        , m_flags(flags)
        , m_size(size)
    {}

    std::expected<void, std::string> SwapChain::CreateRenderTargetHeap(ID3D12Device* device)
    {
        // A descriptor is a short note for the video card: where a resource is and how to read it. Descriptors live in
        // heaps, arrays with a fixed length.
        const D3D12_DESCRIPTOR_HEAP_DESC heapDescription{
            .Type = D3D12_DESCRIPTOR_HEAP_TYPE_RTV,
            .NumDescriptors = BufferCount * 2, // First all views for the scene, then all for the interface
        };
        const HRESULT result = device->CreateDescriptorHeap(&heapDescription, IID_PPV_ARGS(&m_renderTargetHeap));
        if (FAILED(result))
            return std::unexpected(DescribeFailure("CreateDescriptorHeap", result));

        m_renderTargetHeap->SetName(L"Render targets of the swap chain");
        // The size of one descriptor differs between video cards.
        m_descriptorSize = device->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_RTV);

        return {};
    }

    std::expected<void, std::string> SwapChain::CreateRenderTargets(ID3D12Device* device)
    {
        const CD3DX12_CPU_DESCRIPTOR_HANDLE firstView(m_renderTargetHeap->GetCPUDescriptorHandleForHeapStart());
        for (UINT index = 0; index < BufferCount; ++index)
        {
            const HRESULT result = m_swapChain->GetBuffer(index, IID_PPV_ARGS(&m_buffers[index]));
            if (FAILED(result))
                return std::unexpected(DescribeFailure("GetBuffer", result));

            m_buffers[index]->SetName(std::format(L"Back buffer {}", index).c_str());

            D3D12_RENDER_TARGET_VIEW_DESC viewDescription{
                .Format = RenderTargetFormat,
                .ViewDimension = D3D12_RTV_DIMENSION_TEXTURE2D,
            };
            device->CreateRenderTargetView(
                m_buffers[index].Get(), &viewDescription,
                CD3DX12_CPU_DESCRIPTOR_HANDLE(firstView, static_cast<INT>(index), m_descriptorSize));

            viewDescription.Format = InterfaceTargetFormat;
            device->CreateRenderTargetView(
                m_buffers[index].Get(), &viewDescription,
                CD3DX12_CPU_DESCRIPTOR_HANDLE(firstView, static_cast<INT>(BufferCount + index), m_descriptorSize));
        }

        return {};
    }

    std::expected<void, std::string> SwapChain::Resize(ID3D12Device* device, Platform::WindowSize size)
    {
        // DXGI replaces the pictures only when nobody holds the old ones.
        for (ComPtr<ID3D12Resource>& buffer : m_buffers)
            buffer.Reset();

        // The flags have to be the ones of the creation.
        const HRESULT result = m_swapChain->ResizeBuffers(BufferCount, static_cast<UINT>(size.width),
                                                          static_cast<UINT>(size.height), InterfaceTargetFormat, m_flags);
        if (FAILED(result))
            return std::unexpected(DescribeFailure("ResizeBuffers", result));

        m_size = size;
        Log::Write(LogCategory::Renderer, LogLevel::Debug, "Picture: {}x{} pixels", size.width, size.height);

        return CreateRenderTargets(device);
    }

    Platform::WindowSize SwapChain::GetSize() const noexcept
    {
        return m_size;
    }

    void SwapChain::WaitUntilReady() const
    {
        // If something is wrong with the video card, the event may never come. The game must not hang then: Present() will
        // tell what has happened.
        constexpr DWORD TimeoutInMilliseconds = 1000;
        WaitForSingleObjectEx(m_readyEvent.Get(), TimeoutInMilliseconds, TRUE);
    }

    std::expected<void, std::string> SwapChain::Present(bool isVSyncOn)
    {
        // How many refreshes of the monitor to wait for.
        const UINT interval = isVSyncOn ? 1 : 0;
        const bool isTearingAllowed = !isVSyncOn && (m_flags & DXGI_SWAP_CHAIN_FLAG_ALLOW_TEARING) != 0;

        return CheckResult("Present", m_swapChain->Present(interval, isTearingAllowed ? DXGI_PRESENT_ALLOW_TEARING : 0));
    }

    ID3D12Resource* SwapChain::GetBackBuffer() const
    {
        return m_buffers[m_swapChain->GetCurrentBackBufferIndex()].Get();
    }

    D3D12_CPU_DESCRIPTOR_HANDLE SwapChain::GetRenderTarget() const
    {
        return CD3DX12_CPU_DESCRIPTOR_HANDLE(m_renderTargetHeap->GetCPUDescriptorHandleForHeapStart(),
                                             static_cast<INT>(m_swapChain->GetCurrentBackBufferIndex()), m_descriptorSize);
    }

    D3D12_CPU_DESCRIPTOR_HANDLE SwapChain::GetInterfaceTarget() const
    {
        return CD3DX12_CPU_DESCRIPTOR_HANDLE(m_renderTargetHeap->GetCPUDescriptorHandleForHeapStart(),
                                             static_cast<INT>(BufferCount + m_swapChain->GetCurrentBackBufferIndex()),
                                             m_descriptorSize);
    }
}
