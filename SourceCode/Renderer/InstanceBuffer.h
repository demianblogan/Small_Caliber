#pragma once

#include "Renderer/Device.h"

#include <cstddef>
#include <expected>
#include <span>
#include <string>

namespace SmallCaliber::Renderer
{
    // Memory that the processor writes in every frame and the vertex shader reads: what the copies of a thing do not share.
    // Every frame in flight needs its own.
    class InstanceBuffer
    {
    public:
        // Replaces the old content, which the video card must not need any more. The buffer grows when it is too small.
        [[nodiscard]] std::expected<void, std::string> Write(const Device& device, std::span<const std::byte> instances);

        // 0 before the first writing.
        [[nodiscard]] D3D12_GPU_VIRTUAL_ADDRESS GetAddress() const noexcept;

    private:
        Microsoft::WRL::ComPtr<D3D12MA::Allocation> m_buffer;
        std::size_t m_capacity = 0; // In bytes
    };
}
