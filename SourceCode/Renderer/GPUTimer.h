#pragma once

#include "Core/Time/Clock.h"
#include "Renderer/Device.h"
#include "Renderer/PassTime.h"

#include <cstddef>
#include <cstdint>
#include <expected>
#include <string>
#include <string_view>
#include <vector>

namespace SmallCaliber::Renderer
{
    // How long the video card worked on a frame.
    struct GPUTimes
    {
        Core::Duration frame{};

        // In the order in which they ran.
        std::vector<PassTime> passes;
    };

    // Measures how long the video card works on a frame and on every pass in it. The processor cannot do that: when it has
    // given out the commands, the card has not even started. So the card writes down the time itself, and the result is read
    // when it is done.
    class GPUTimer
    {
    public:
        [[nodiscard]] static std::expected<GPUTimer, std::string> Create(const Device& device, ID3D12CommandQueue* queue,
                                                                         std::size_t framesInFlight);

        // These stand around the commands that are measured, in the same command list.
        void Start(ID3D12GraphicsCommandList* commandList, std::size_t frameIndex);
        void Stop(ID3D12GraphicsCommandList* commandList, std::size_t frameIndex);

        // Called after every pass between them. The pass has all the time since the one before.
        void FinishPass(ID3D12GraphicsCommandList* commandList, std::size_t frameIndex, std::string_view name);

        // The times of the last frame with this index, 0 if there was none. The card must be done with that frame.
        [[nodiscard]] GPUTimes Read(std::size_t frameIndex) const;

    private:
        struct Frame
        {
            std::vector<std::string> passNames;
            bool isMeasured = false;
        };

        GPUTimer(Microsoft::WRL::ComPtr<ID3D12QueryHeap> queryHeap, Microsoft::WRL::ComPtr<D3D12MA::Allocation> results,
                 std::uint64_t ticksPerSecond, std::size_t framesInFlight);

        // The clock of the card may be reset, for example when the computer wakes up from sleep. Then the time is 0.
        [[nodiscard]] Core::Duration CalculateTime(std::uint64_t start, std::uint64_t end) const;

        Microsoft::WRL::ComPtr<ID3D12QueryHeap> m_queryHeap;
        Microsoft::WRL::ComPtr<D3D12MA::Allocation> m_results; // Memory that the card writes and the processor reads
        std::uint64_t m_ticksPerSecond;
        std::vector<Frame> m_frames; // One for each frame in flight
    };
}
