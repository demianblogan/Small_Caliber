#pragma once

#include "Core/Time/Clock.h"
#include "Renderer/Device.h"

#include <cstddef>
#include <cstdint>
#include <expected>
#include <string>
#include <vector>

namespace SmallCaliber::Renderer
{
    // Measures how long the video card works on a frame. The processor cannot do that: when it has given out the commands,
    // the card has not even started. So the card writes down the time itself, and the result is read when it is done.
    class GPUTimer
    {
    public:
        [[nodiscard]] static std::expected<GPUTimer, std::string> Create(const Device& device, ID3D12CommandQueue* queue,
                                                                         std::size_t framesInFlight);

        // These stand around the commands that are measured, in the same command list.
        void Start(ID3D12GraphicsCommandList* commandList, std::size_t frameIndex) const;
        void Stop(ID3D12GraphicsCommandList* commandList, std::size_t frameIndex);

        // The time of the last frame with this index, 0 if there was none. The card must be done with that frame.
        [[nodiscard]] Core::Duration Read(std::size_t frameIndex) const;

    private:
        GPUTimer(Microsoft::WRL::ComPtr<ID3D12QueryHeap> queryHeap, Microsoft::WRL::ComPtr<D3D12MA::Allocation> results,
                 std::uint64_t ticksPerSecond, std::size_t framesInFlight);

        Microsoft::WRL::ComPtr<ID3D12QueryHeap> m_queryHeap;
        Microsoft::WRL::ComPtr<D3D12MA::Allocation> m_results; // Memory that the card writes and the processor reads
        std::uint64_t m_ticksPerSecond;
        std::vector<bool> m_isMeasured; // For each frame in flight
    };
}
