#include "Renderer/UploadBuffer.h"

#include "Renderer/DirectXError.h"

#include <directx/d3dx12_core.h>

#include <algorithm>
#include <cstring>
#include <utility>

namespace SmallCaliber::Renderer
{
    std::expected<void, std::string> UploadBuffer::Write(const Device& device, std::span<const std::byte> content)
    {
        constexpr std::size_t MinCapacity = 65536;
        const std::size_t neededCapacity = std::max(content.size(), MinCapacity);
        if (neededCapacity > m_capacity)
        {
            // Twice as much as needed, so that a scene that grows slowly does not get a new buffer in every frame.
            const std::size_t newCapacity = neededCapacity * 2;
            const D3D12MA::CALLOCATION_DESC allocationDescription(D3D12_HEAP_TYPE_UPLOAD);
            const CD3DX12_RESOURCE_DESC description = CD3DX12_RESOURCE_DESC::Buffer(newCapacity);

            Microsoft::WRL::ComPtr<D3D12MA::Allocation> buffer;
            const HRESULT result = device.GetAllocator()->CreateResource(
                &allocationDescription, &description, D3D12_RESOURCE_STATE_GENERIC_READ, nullptr, &buffer, IID_NULL, nullptr);
            if (FAILED(result))
                return std::unexpected(DescribeFailure("CreateResource of an upload buffer", result));

            buffer->GetResource()->SetName(L"Upload buffer");
            m_buffer = std::move(buffer);
            m_capacity = newCapacity;
        }

        if (content.empty())
            return {};

        void* target = nullptr;
        const CD3DX12_RANGE nothingIsRead(0, 0);
        const HRESULT result = m_buffer->GetResource()->Map(0, &nothingIsRead, &target);
        if (FAILED(result))
            return std::unexpected(DescribeFailure("Map of an upload buffer", result));

        std::memcpy(target, content.data(), content.size_bytes());
        m_buffer->GetResource()->Unmap(0, nullptr);

        return {};
    }

    D3D12_GPU_VIRTUAL_ADDRESS UploadBuffer::GetAddress() const noexcept
    {
        return m_buffer != nullptr ? m_buffer->GetResource()->GetGPUVirtualAddress() : 0;
    }
}
