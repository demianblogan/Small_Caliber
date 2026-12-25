#include "Renderer/GPUTimer.h"

#include "Renderer/DirectXError.h"

#include <directx/d3dx12_core.h>

#include <chrono>
#include <utility>

namespace SmallCaliber::Renderer
{
    using Microsoft::WRL::ComPtr;

    namespace
    {
        // Every frame has two moments: its start and its end.
        constexpr UINT QueriesPerFrame = 2;

        UINT GetFirstQuery(std::size_t frameIndex)
        {
            return static_cast<UINT>(frameIndex) * QueriesPerFrame;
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

        return GPUTimer(std::move(queryHeap), std::move(results), ticksPerSecond, framesInFlight);
    }

    GPUTimer::GPUTimer(ComPtr<ID3D12QueryHeap> queryHeap, ComPtr<D3D12MA::Allocation> results, std::uint64_t ticksPerSecond,
                       std::size_t framesInFlight)
        : m_queryHeap(std::move(queryHeap))
        , m_results(std::move(results))
        , m_ticksPerSecond(ticksPerSecond)
        , m_isMeasured(framesInFlight, false)
    {}

    void GPUTimer::Start(ID3D12GraphicsCommandList* commandList, std::size_t frameIndex) const
    {
        // A timestamp is a moment, so it has only an end and no beginning.
        commandList->EndQuery(m_queryHeap.Get(), D3D12_QUERY_TYPE_TIMESTAMP, GetFirstQuery(frameIndex));
    }

    void GPUTimer::Stop(ID3D12GraphicsCommandList* commandList, std::size_t frameIndex)
    {
        const UINT firstQuery = GetFirstQuery(frameIndex);
        commandList->EndQuery(m_queryHeap.Get(), D3D12_QUERY_TYPE_TIMESTAMP, firstQuery + 1);
        commandList->ResolveQueryData(m_queryHeap.Get(), D3D12_QUERY_TYPE_TIMESTAMP, firstQuery, QueriesPerFrame,
                                      m_results->GetResource(), firstQuery * sizeof(UINT64));
        m_isMeasured[frameIndex] = true;
    }

    Core::Duration GPUTimer::Read(std::size_t frameIndex) const
    {
        if (!m_isMeasured[frameIndex])
            return Core::Duration::zero();

        const SIZE_T firstQuery = GetFirstQuery(frameIndex);
        const CD3DX12_RANGE readRange(firstQuery * sizeof(UINT64), (firstQuery + QueriesPerFrame) * sizeof(UINT64));
        void* data = nullptr;
        if (FAILED(m_results->GetResource()->Map(0, &readRange, &data)))
            return Core::Duration::zero();

        const UINT64* timestamps = static_cast<const UINT64*>(data) + firstQuery;
        const UINT64 start = timestamps[0];
        const UINT64 end = timestamps[1];
        const CD3DX12_RANGE nothingIsWritten(0, 0);
        m_results->GetResource()->Unmap(0, &nothingIsWritten);

        // The clock of the card may be reset, for example when the computer wakes up from sleep.
        if (end < start)
            return Core::Duration::zero();

        const std::chrono::duration<double> seconds(static_cast<double>(end - start) / static_cast<double>(m_ticksPerSecond));

        return std::chrono::duration_cast<Core::Duration>(seconds);
    }
}
