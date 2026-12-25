#include "Renderer/ResourceUploader.h"

#include "Renderer/DirectXError.h"

#include <directx/d3dx12_core.h>

#include <cassert>
#include <cstring>
#include <format>
#include <utility>

namespace SmallCaliber::Renderer
{
    using Microsoft::WRL::ComPtr;

    std::expected<ResourceUploader, std::string> ResourceUploader::Create(const Device& device)
    {
        ComPtr<ID3D12CommandAllocator> commandAllocator;
        HRESULT result =
            device.GetDevice()->CreateCommandAllocator(D3D12_COMMAND_LIST_TYPE_DIRECT, IID_PPV_ARGS(&commandAllocator));
        if (FAILED(result))
            return std::unexpected(DescribeFailure("CreateCommandAllocator", result));

        // CreateCommandList (without the 1) makes a list that is already open.
        ComPtr<ID3D12GraphicsCommandList> commandList;
        result = device.GetDevice()->CreateCommandList(0, D3D12_COMMAND_LIST_TYPE_DIRECT, commandAllocator.Get(), nullptr,
                                                       IID_PPV_ARGS(&commandList));
        if (FAILED(result))
            return std::unexpected(DescribeFailure("CreateCommandList", result));

        commandAllocator->SetName(L"Commands of the uploader");
        commandList->SetName(L"Command list of the uploader");

        return ResourceUploader(device.GetAllocator(), std::move(commandAllocator), std::move(commandList));
    }

    ResourceUploader::ResourceUploader(D3D12MA::Allocator* allocator, ComPtr<ID3D12CommandAllocator> commandAllocator,
                                       ComPtr<ID3D12GraphicsCommandList> commandList) noexcept
        : m_allocator(allocator)
        , m_commandAllocator(std::move(commandAllocator))
        , m_commandList(std::move(commandList))
    {}

    std::expected<ComPtr<D3D12MA::Allocation>, std::string> ResourceUploader::CreateBuffer(std::span<const std::byte> data,
                                                                                           std::string_view name)
    {
        assert(!data.empty()); // Direct3D has no empty buffers

        // An upload heap is memory that the processor writes and the card reads. Its state never changes.
        std::expected<ComPtr<D3D12MA::Allocation>, std::string> staging =
            AllocateBuffer(data.size(), D3D12_HEAP_TYPE_UPLOAD, D3D12_RESOURCE_STATE_GENERIC_READ);
        if (!staging.has_value())
            return staging;

        void* target = nullptr;
        const CD3DX12_RANGE nothingIsRead(0, 0);
        const HRESULT result = (*staging)->GetResource()->Map(0, &nothingIsRead, &target);
        if (FAILED(result))
            return std::unexpected(DescribeFailure("Map", result));

        std::memcpy(target, data.data(), data.size());
        (*staging)->GetResource()->Unmap(0, nullptr);

        std::expected<ComPtr<D3D12MA::Allocation>, std::string> buffer =
            AllocateBuffer(data.size(), D3D12_HEAP_TYPE_DEFAULT, D3D12_RESOURCE_STATE_COMMON);
        if (!buffer.has_value())
            return buffer;

        const std::wstring wideName(name.begin(), name.end());
        (*buffer)->GetResource()->SetName(wideName.c_str());
        (*staging)->GetResource()->SetName(std::format(L"Staging buffer of {}", wideName).c_str());

        // No barriers: a buffer in the state COMMON takes the state that its first use needs, and returns to COMMON when
        // the card has finished the command list.
        m_commandList->CopyBufferRegion((*buffer)->GetResource(), 0, (*staging)->GetResource(), 0, data.size());
        m_stagingBuffers.push_back(std::move(*staging));

        return buffer;
    }

    std::expected<void, std::string> ResourceUploader::Finish(CommandQueue& commandQueue)
    {
        if (const auto closed = CheckResult("Close of the command list", m_commandList->Close()); !closed.has_value())
            return closed;

        commandQueue.Execute(m_commandList.Get());
        if (const auto waited = commandQueue.WaitForIdle(); !waited.has_value())
            return waited;

        m_stagingBuffers.clear();

        return {};
    }

    std::expected<ComPtr<D3D12MA::Allocation>, std::string> ResourceUploader::AllocateBuffer(std::size_t size,
                                                                                             D3D12_HEAP_TYPE heapType,
                                                                                             D3D12_RESOURCE_STATES state) const
    {
        const D3D12MA::CALLOCATION_DESC allocationDescription(heapType);
        const CD3DX12_RESOURCE_DESC resourceDescription = CD3DX12_RESOURCE_DESC::Buffer(size);

        // The allocation owns the resource, so a separate pointer to it is not needed.
        ComPtr<D3D12MA::Allocation> allocation;
        const HRESULT result = m_allocator->CreateResource(&allocationDescription, &resourceDescription, state, nullptr,
                                                           &allocation, IID_NULL, nullptr);
        if (FAILED(result))
            return std::unexpected(
                std::format("{} for a buffer of {} bytes", DescribeFailure("CreateResource", result), size));

        return allocation;
    }
}
