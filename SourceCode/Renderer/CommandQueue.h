#pragma once

#include <directx/d3d12.h>
#include <wrl/client.h>

#include <cstdint>
#include <expected>
#include <string>

namespace SmallCaliber::Renderer
{
    // The way work gets to the video card. Command lists are put into the queue, and the card runs them later, while the
    // processor already goes on. The fence tells how far the card has come: a counter that the card sets to a value when
    // it reaches the place in the queue where the value was put.
    class CommandQueue
    {
    public:
        [[nodiscard]] static std::expected<CommandQueue, std::string> Create(ID3D12Device* device);

        // The list must be closed.
        void Execute(ID3D12CommandList* commandList);

        // Puts the next fence value behind everything that is in the queue now, and returns it.
        [[nodiscard]] std::expected<std::uint64_t, std::string> Signal();

        // Waits until the card has reached the value.
        [[nodiscard]] std::expected<void, std::string> WaitFor(std::uint64_t fenceValue);

        // Waits until the card has nothing left to do. Needed before something it may still use is destroyed.
        [[nodiscard]] std::expected<void, std::string> WaitForIdle();

        [[nodiscard]] ID3D12CommandQueue* GetQueue() const noexcept;

    private:
        CommandQueue(Microsoft::WRL::ComPtr<ID3D12CommandQueue> queue, Microsoft::WRL::ComPtr<ID3D12Fence> fence) noexcept;

        Microsoft::WRL::ComPtr<ID3D12CommandQueue> m_queue;
        Microsoft::WRL::ComPtr<ID3D12Fence> m_fence;
        std::uint64_t m_lastFenceValue = 0;
    };
}
