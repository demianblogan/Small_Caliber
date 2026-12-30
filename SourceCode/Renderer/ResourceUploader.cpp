#include "Renderer/ResourceUploader.h"

#include "Renderer/DirectXError.h"

#include <directx/d3dx12_barriers.h>
#include <directx/d3dx12_core.h>
#include <directx/d3dx12_resource_helpers.h>

#include <algorithm>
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

        return ResourceUploader(device.GetDevice(), device.GetAllocator(), std::move(commandAllocator),
                                std::move(commandList));
    }

    ResourceUploader::ResourceUploader(ID3D12Device* device, D3D12MA::Allocator* allocator,
                                       ComPtr<ID3D12CommandAllocator> commandAllocator,
                                       ComPtr<ID3D12GraphicsCommandList> commandList) noexcept
        : m_device(device)
        , m_allocator(allocator)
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

    std::expected<ComPtr<D3D12MA::Allocation>, std::string> ResourceUploader::CreateTexture(const TextureData& data,
                                                                                            DXGI_FORMAT format,
                                                                                            std::string_view name)
    {
        assert(!data.levels.empty());

        const auto levelCount = static_cast<UINT>(data.levels.size());
        CD3DX12_RESOURCE_DESC description =
            CD3DX12_RESOURCE_DESC::Tex2D(format, static_cast<UINT64>(data.levels.front().width),
                                         static_cast<UINT>(data.levels.front().height), 1, static_cast<UINT16>(levelCount));
        // Keeps the driver from compressing the texture by itself. On Intel UHD Graphics the compressed one sometimes showed
        // wrong values wherever the right ones are 0: after another level was loaded, an empty meadow was sand.
        if (data.format == TextureFormat::RGBA)
            description.Flags |= D3D12_RESOURCE_FLAG_ALLOW_SIMULTANEOUS_ACCESS;

        // Every texture has memory of its own: in memory that another one has left, the same mistake was seen before, and an
        // aliasing barrier did not help.
        const D3D12MA::CALLOCATION_DESC allocationDescription(D3D12_HEAP_TYPE_DEFAULT, D3D12MA::ALLOCATION_FLAG_COMMITTED);
        ComPtr<D3D12MA::Allocation> texture;
        const HRESULT result = m_allocator->CreateResource(&allocationDescription, &description, D3D12_RESOURCE_STATE_COMMON,
                                                           nullptr, &texture, IID_NULL, nullptr);
        if (FAILED(result))
            return std::unexpected(std::format("{} for the texture {}", DescribeFailure("CreateResource", result), name));

        const std::wstring wideName(name.begin(), name.end());
        texture->GetResource()->SetName(wideName.c_str());

        // In a buffer the rows of a texture have gaps between them; the size counts them too.
        const UINT64 stagingSize = GetRequiredIntermediateSize(texture->GetResource(), 0, levelCount);
        std::expected<ComPtr<D3D12MA::Allocation>, std::string> staging =
            AllocateBuffer(static_cast<std::size_t>(stagingSize), D3D12_HEAP_TYPE_UPLOAD, D3D12_RESOURCE_STATE_GENERIC_READ);
        if (!staging.has_value())
            return staging;

        (*staging)->GetResource()->SetName(std::format(L"Staging buffer of {}", wideName).c_str());

        std::vector<D3D12_SUBRESOURCE_DATA> levels;
        for (const TextureLevel& level : data.levels)
        {
            const TextureLayout layout = CalculateTextureLayout(data.format, level.width, level.height);
            levels.push_back(D3D12_SUBRESOURCE_DATA{
                .pData = level.bytes.data(),
                .RowPitch = static_cast<LONG_PTR>(layout.bytesPerRow),
                .SlicePitch = static_cast<LONG_PTR>(layout.bytesPerRow * layout.rowCount),
            });
        }

        // Writes the levels into the staging buffer and records the copying from it. The copying itself brings the texture
        // from the state COMMON to COPY_DEST.
        if (UpdateSubresources(m_commandList.Get(), texture->GetResource(), (*staging)->GetResource(), 0, 0, levelCount,
                               levels.data()) == 0)
            return std::unexpected(std::format("The texture {} could not be copied", name));

        // A texture is stored in different ways for copying and for reading, so the card has to change it.
        const CD3DX12_RESOURCE_BARRIER startReading = CD3DX12_RESOURCE_BARRIER::Transition(
            texture->GetResource(), D3D12_RESOURCE_STATE_COPY_DEST,
            D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE | D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE);
        m_commandList->ResourceBarrier(1, &startReading);
        m_stagingBuffers.push_back(std::move(*staging));

        return texture;
    }

    std::expected<void, std::string> ResourceUploader::UpdateTexture(ID3D12Resource* texture, const TextureData& part,
                                                                     glm::ivec2 firstPixel)
    {
        assert(part.format == TextureFormat::RGBA);

        const D3D12_RESOURCE_DESC description = texture->GetDesc();
        for (UINT index = 0; index < description.MipLevels && index < part.levels.size(); ++index)
        {
            const int step = 1 << index; // Pixels of the largest level in one of this
            if (firstPixel.x % step != 0 || firstPixel.y % step != 0)
                break;

            // At the edge of the texture a level may have no pixels for the last ones of the part.
            const TextureLevel& level = part.levels[index];
            const glm::ivec2 first = firstPixel / step;
            const int width = std::min(level.width, std::max(static_cast<int>(description.Width) / step, 1) - first.x);
            const int height = std::min(level.height, std::max(static_cast<int>(description.Height) / step, 1) - first.y);
            if (width <= 0 || height <= 0)
                break;

            const CD3DX12_RESOURCE_DESC levelDescription =
                CD3DX12_RESOURCE_DESC::Tex2D(description.Format, static_cast<UINT64>(width), static_cast<UINT>(height), 1, 1);
            D3D12_PLACED_SUBRESOURCE_FOOTPRINT footprint{};
            UINT64 stagingSize = 0;
            m_device->GetCopyableFootprints(&levelDescription, 0, 1, 0, &footprint, nullptr, nullptr, &stagingSize);
            std::expected<ComPtr<D3D12MA::Allocation>, std::string> staging = AllocateBuffer(
                static_cast<std::size_t>(stagingSize), D3D12_HEAP_TYPE_UPLOAD, D3D12_RESOURCE_STATE_GENERIC_READ);
            if (!staging.has_value())
                return std::unexpected(staging.error());

            void* target = nullptr;
            const CD3DX12_RANGE nothingIsRead(0, 0);
            if (const HRESULT result = (*staging)->GetResource()->Map(0, &nothingIsRead, &target); FAILED(result))
                return std::unexpected(DescribeFailure("Map", result));

            const std::size_t bytesPerRow = CalculateTextureLayout(part.format, level.width, level.height).bytesPerRow;
            const std::size_t copiedPerRow = CalculateTextureLayout(part.format, width, height).bytesPerRow;
            for (int row = 0; row < height; ++row)
                std::memcpy(static_cast<std::byte*>(target) + static_cast<std::size_t>(row) * footprint.Footprint.RowPitch,
                            level.bytes.data() + static_cast<std::size_t>(row) * bytesPerRow, copiedPerRow);
            (*staging)->GetResource()->Unmap(0, nullptr);

            // No barrier before it: after its last use the texture has returned to the state COMMON.
            const CD3DX12_TEXTURE_COPY_LOCATION from((*staging)->GetResource(), footprint);
            const CD3DX12_TEXTURE_COPY_LOCATION to(texture, index);
            m_commandList->CopyTextureRegion(&to, static_cast<UINT>(first.x), static_cast<UINT>(first.y), 0, &from, nullptr);
            m_stagingBuffers.push_back(std::move(*staging));
        }

        return {};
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
