#pragma once

#include "Platform/DisplayResolutions.h"

#include <directx/d3d12.h>
#include <dxgi1_6.h>
#include <wrl/client.h>
#include <wrl/wrappers/corewrappers.h>

#include <array>
#include <expected>
#include <string>

namespace SmallCaliber::Renderer
{
    // The pictures that are shown in the window one after another. While one is on the screen, the next is being drawn.
    class SwapChain
    {
    public:
        // Monitors expect sRGB, where the numbers grow like the eye sees brightness. The card does not convert anything: the
        // tone mapping does it for the scene, and the colors of the interface are in sRGB already.
        static constexpr DXGI_FORMAT Format = DXGI_FORMAT_R8G8B8A8_UNORM;

        [[nodiscard]] static std::expected<SwapChain, std::string> Create(IDXGIFactory6* factory, ID3D12Device* device,
                                                                          ID3D12CommandQueue* queue, HWND window,
                                                                          Platform::WindowSize size);

        // Makes the pictures as large as the window. The video card must be done with all of them.
        [[nodiscard]] std::expected<void, std::string> Resize(ID3D12Device* device, Platform::WindowSize size);

        [[nodiscard]] Platform::WindowSize GetSize() const noexcept;

        // Waits until the screen is ready to take one more picture. Called before the input of the frame is read: a frame
        // that waited after that would show input that is already old.
        void WaitUntilReady() const;

        // Shows the current picture and goes on to the next one. With V-Sync it appears at the next refresh of the monitor,
        // so there are never more pictures than refreshes. Without it, it appears at once, in the middle of a refresh: a
        // moving picture may look cut into two parts.
        [[nodiscard]] std::expected<void, std::string> Present(bool isVSyncOn);

        // The picture to draw now.
        [[nodiscard]] ID3D12Resource* GetBackBuffer() const;

        // Where drawing commands find this picture: its render target view.
        [[nodiscard]] D3D12_CPU_DESCRIPTOR_HANDLE GetRenderTarget() const;

    private:
        // One picture on the screen, one waiting for it and one being drawn.
        static constexpr UINT BufferCount = 3;

        SwapChain(Microsoft::WRL::ComPtr<IDXGISwapChain4> swapChain, HANDLE readyEvent, UINT flags,
                  Platform::WindowSize size) noexcept;

        [[nodiscard]] std::expected<void, std::string> CreateRenderTargetHeap(ID3D12Device* device);
        [[nodiscard]] std::expected<void, std::string> CreateRenderTargets(ID3D12Device* device);

        Microsoft::WRL::ComPtr<IDXGISwapChain4> m_swapChain;
        Microsoft::WRL::Wrappers::Event m_readyEvent;
        UINT m_flags;
        Platform::WindowSize m_size;

        std::array<Microsoft::WRL::ComPtr<ID3D12Resource>, BufferCount> m_buffers;
        Microsoft::WRL::ComPtr<ID3D12DescriptorHeap> m_renderTargetHeap;
        UINT m_descriptorSize = 0;
    };
}
