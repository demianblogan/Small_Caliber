#include "Renderer/GPUTimer.h"

#include "Core/BuildConfiguration.h"
#include "Core/Profiling/VideoCardTimeline.h"
#include "Renderer/DirectXError.h"

#include <directx/d3dx12_core.h>

#include <cassert>
#include <chrono>
#include <utility>

namespace SmallCaliber::Renderer
{
    using Microsoft::WRL::ComPtr;

    namespace
    {
        // The start of a frame, the end of every pass and the end of the frame.
        constexpr UINT QueriesPerFrame = 32;
        constexpr std::size_t MaxPassCount = QueriesPerFrame - 2;

        UINT GetFirstQuery(std::size_t frameIndex)
        {
            return static_cast<UINT>(frameIndex) * QueriesPerFrame;
        }

        // For the profiler: different for all passes of the frames in work.
        std::uint16_t GetPassNumber(std::size_t frameIndex, std::size_t passIndex)
        {
            return static_cast<std::uint16_t>(GetFirstQuery(frameIndex) + passIndex);
        }

        std::uint64_t ReadClock(ID3D12CommandQueue* queue)
        {
            UINT64 videoCardTime = 0;
            UINT64 processorTime = 0;
            queue->GetClockCalibration(&videoCardTime, &processorTime);

            return videoCardTime;
        }
    }

    std::expected<GPUTimer, std::string> GPUTimer::Create(const Device& device, ID3D12CommandQueue* queue,
                                                          std::size_t framesInFlight)
    {
        UINT64 ticksPerSecond = 0;
        HRESULT result = queue->GetTimestampFrequency(&ticksPerSecond);
        if (FAILED(result))
            return std::unexpected(DescribeFailure("GetTimestampFrequency", result));

        const UINT queryCount = GetFirstQuery(framesInFlight);
        const D3D12_QUERY_HEAP_DESC heapDescription{.Type = D3D12_QUERY_HEAP_TYPE_TIMESTAMP, .Count = queryCount};
        ComPtr<ID3D12QueryHeap> queryHeap;
        result = device.GetDevice()->CreateQueryHeap(&heapDescription, IID_PPV_ARGS(&queryHeap));
        if (FAILED(result))
            return std::unexpected(DescribeFailure("CreateQueryHeap", result));

        const D3D12MA::CALLOCATION_DESC allocationDescription(D3D12_HEAP_TYPE_READBACK);
        const CD3DX12_RESOURCE_DESC bufferDescription = CD3DX12_RESOURCE_DESC::Buffer(queryCount * sizeof(UINT64));
        ComPtr<D3D12MA::Allocation> results;
        result = device.GetAllocator()->CreateResource(&allocationDescription, &bufferDescription,
                                                       D3D12_RESOURCE_STATE_COPY_DEST, nullptr, &results, IID_NULL, nullptr);
        if (FAILED(result))
            return std::unexpected(DescribeFailure("CreateResource for the GPU timer", result));

        queryHeap->SetName(L"Timestamps");
        results->GetResource()->SetName(L"Results of the timestamps");

        if constexpr (Core::IsProfilerBuild)
            Core::VideoCardTimeline::Start(ReadClock(queue), ticksPerSecond);

        return GPUTimer(queue, std::move(queryHeap), std::move(results), ticksPerSecond, framesInFlight);
    }

    GPUTimer::GPUTimer(ComPtr<ID3D12CommandQueue> queue, ComPtr<ID3D12QueryHeap> queryHeap,
                       ComPtr<D3D12MA::Allocation> results, std::uint64_t ticksPerSecond, std::size_t framesInFlight)
        : m_queue(std::move(queue))
        , m_queryHeap(std::move(queryHeap))
        , m_results(std::move(results))
        , m_ticksPerSecond(ticksPerSecond)
        , m_frames(framesInFlight)
    {}

    void GPUTimer::Start(ID3D12GraphicsCommandList* commandList, std::size_t frameIndex)
    {
        if constexpr (Core::IsProfilerBuild)
            SynchronizeProfiler();

        m_frames[frameIndex].passNames.clear();

        // A timestamp is a moment, so it has only an end and no beginning.
        commandList->EndQuery(m_queryHeap.Get(), D3D12_QUERY_TYPE_TIMESTAMP, GetFirstQuery(frameIndex));
    }

    void GPUTimer::Stop(ID3D12GraphicsCommandList* commandList, std::size_t frameIndex)
    {
        Frame& frame = m_frames[frameIndex];
        const UINT firstQuery = GetFirstQuery(frameIndex);
        const UINT lastQuery = firstQuery + static_cast<UINT>(frame.passNames.size()) + 1;
        commandList->EndQuery(m_queryHeap.Get(), D3D12_QUERY_TYPE_TIMESTAMP, lastQuery);
        commandList->ResolveQueryData(m_queryHeap.Get(), D3D12_QUERY_TYPE_TIMESTAMP, firstQuery, lastQuery - firstQuery + 1,
                                      m_results->GetResource(), firstQuery * sizeof(UINT64));
        frame.isMeasured = true;
    }

    void GPUTimer::StartPass(std::size_t frameIndex, std::string_view name)
    {
        std::vector<std::string>& passNames = m_frames[frameIndex].passNames;
        assert(passNames.size() < MaxPassCount);

        Core::VideoCardTimeline::StartPass(GetPassNumber(frameIndex, passNames.size()), name);
        passNames.emplace_back(name);
    }

    void GPUTimer::FinishPass(ID3D12GraphicsCommandList* commandList, std::size_t frameIndex)
    {
        const std::vector<std::string>& passNames = m_frames[frameIndex].passNames;
        Core::VideoCardTimeline::FinishPass(GetPassNumber(frameIndex, passNames.size() - 1));
        commandList->EndQuery(m_queryHeap.Get(), D3D12_QUERY_TYPE_TIMESTAMP,
                              GetFirstQuery(frameIndex) + static_cast<UINT>(passNames.size()));
    }

    GPUTimes GPUTimer::Read(std::size_t frameIndex) const
    {
        const Frame& frame = m_frames[frameIndex];
        if (!frame.isMeasured)
            return {};

        const std::size_t passCount = frame.passNames.size();
        const SIZE_T firstQuery = GetFirstQuery(frameIndex);
        const CD3DX12_RANGE readRange(firstQuery * sizeof(UINT64), (firstQuery + passCount + 2) * sizeof(UINT64));
        void* data = nullptr;
        if (FAILED(m_results->GetResource()->Map(0, &readRange, &data)))
            return {};

        const UINT64* timestamps = static_cast<const UINT64*>(data) + firstQuery;
        GPUTimes times{.frame = CalculateTime(timestamps[0], timestamps[passCount + 1]), .passes = {}};
        for (std::size_t index = 0; index < passCount; ++index)
        {
            times.passes.push_back(
                PassTime{.name = frame.passNames[index], .time = CalculateTime(timestamps[index], timestamps[index + 1])});
            Core::VideoCardTimeline::SetPassTimes(GetPassNumber(frameIndex, index), timestamps[index], timestamps[index + 1]);
        }

        const CD3DX12_RANGE nothingIsWritten(0, 0);
        m_results->GetResource()->Unmap(0, &nothingIsWritten);

        return times;
    }

    void GPUTimer::SynchronizeProfiler()
    {
        constexpr int FramesBetween = 100;
        if (++m_framesSinceSynchronization < FramesBetween)
            return;

        m_framesSinceSynchronization = 0;
        Core::VideoCardTimeline::Synchronize(ReadClock(m_queue.Get()));
    }

    Core::Duration GPUTimer::CalculateTime(std::uint64_t start, std::uint64_t end) const
    {
        if (end < start)
            return Core::Duration::zero();

        const std::chrono::duration<double> seconds(static_cast<double>(end - start) / static_cast<double>(m_ticksPerSecond));

        return std::chrono::duration_cast<Core::Duration>(seconds);
    }
}
