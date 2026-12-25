#include "Renderer/CommandQueue.h"

#include "Renderer/DirectXError.h"

#include <utility>

namespace SmallCaliber::Renderer
{
    using Microsoft::WRL::ComPtr;

    std::expected<CommandQueue, std::string> CommandQueue::Create(ID3D12Device* device)
    {
        // A direct queue takes every kind of command: drawing, computing and copying.
        const D3D12_COMMAND_QUEUE_DESC description{.Type = D3D12_COMMAND_LIST_TYPE_DIRECT};

        ComPtr<ID3D12CommandQueue> queue;
        HRESULT result = device->CreateCommandQueue(&description, IID_PPV_ARGS(&queue));
        if (FAILED(result))
            return std::unexpected(DescribeFailure("CreateCommandQueue", result));

        ComPtr<ID3D12Fence> fence;
        result = device->CreateFence(0, D3D12_FENCE_FLAG_NONE, IID_PPV_ARGS(&fence));
        if (FAILED(result))
            return std::unexpected(DescribeFailure("CreateFence", result));

        queue->SetName(L"Main queue");
        fence->SetName(L"Fence of the main queue");

        return CommandQueue(std::move(queue), std::move(fence));
    }

    CommandQueue::CommandQueue(ComPtr<ID3D12CommandQueue> queue, ComPtr<ID3D12Fence> fence) noexcept
        : m_queue(std::move(queue))
        , m_fence(std::move(fence))
    {}

    void CommandQueue::Execute(ID3D12CommandList* commandList)
    {
        m_queue->ExecuteCommandLists(1, &commandList);
    }

    std::expected<std::uint64_t, std::string> CommandQueue::Signal()
    {
        const HRESULT result = m_queue->Signal(m_fence.Get(), m_lastFenceValue + 1);
        if (FAILED(result))
            return std::unexpected(DescribeFailure("Signal", result));

        return ++m_lastFenceValue;
    }

    std::expected<void, std::string> CommandQueue::WaitFor(std::uint64_t fenceValue)
    {
        if (m_fence->GetCompletedValue() >= fenceValue)
            return {};

        // Without an event (nullptr) the function itself returns only when the value is reached.
        return CheckResult("SetEventOnCompletion", m_fence->SetEventOnCompletion(fenceValue, nullptr));
    }

    std::expected<void, std::string> CommandQueue::WaitForIdle()
    {
        const std::expected<std::uint64_t, std::string> fenceValue = Signal();
        if (!fenceValue.has_value())
            return std::unexpected(fenceValue.error());

        return WaitFor(*fenceValue);
    }

    ID3D12CommandQueue* CommandQueue::GetQueue() const noexcept
    {
        return m_queue.Get();
    }
}
