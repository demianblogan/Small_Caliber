#include "Renderer/DescriptorHeap.h"

#include "Renderer/DirectXError.h"

#include <directx/d3dx12_root_signature.h>

#include <cassert>
#include <utility>

namespace SmallCaliber::Renderer
{
    using Microsoft::WRL::ComPtr;

    std::expected<DescriptorHeap, std::string> DescriptorHeap::Create(ID3D12Device* device)
    {
        const D3D12_DESCRIPTOR_HEAP_DESC description{
            .Type = D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV,
            .NumDescriptors = Capacity,
            .Flags = D3D12_DESCRIPTOR_HEAP_FLAG_SHADER_VISIBLE,
        };
        ComPtr<ID3D12DescriptorHeap> heap;
        const HRESULT result = device->CreateDescriptorHeap(&description, IID_PPV_ARGS(&heap));
        if (FAILED(result))
            return std::unexpected(DescribeFailure("CreateDescriptorHeap", result));

        heap->SetName(L"Descriptors of the shaders");

        return DescriptorHeap(std::move(heap), device->GetDescriptorHandleIncrementSize(description.Type));
    }

    DescriptorHeap::DescriptorHeap(ComPtr<ID3D12DescriptorHeap> heap, UINT descriptorSize)
        : m_heap(std::move(heap))
        , m_descriptorSize(descriptorSize)
    {
        m_freeIndices.reserve(Capacity);
        for (UINT index = Capacity; index > 0; --index)
            m_freeIndices.push_back(index - 1);
    }

    UINT DescriptorHeap::Allocate()
    {
        assert(!m_freeIndices.empty());

        const UINT index = m_freeIndices.back();
        m_freeIndices.pop_back();

        return index;
    }

    void DescriptorHeap::Free(UINT index)
    {
        assert(index < Capacity);

        m_freeIndices.push_back(index);
    }

    D3D12_CPU_DESCRIPTOR_HANDLE DescriptorHeap::GetCPUHandle(UINT index) const
    {
        return CD3DX12_CPU_DESCRIPTOR_HANDLE(m_heap->GetCPUDescriptorHandleForHeapStart(), static_cast<INT>(index),
                                             m_descriptorSize);
    }

    D3D12_GPU_DESCRIPTOR_HANDLE DescriptorHeap::GetGPUHandle(UINT index) const
    {
        return CD3DX12_GPU_DESCRIPTOR_HANDLE(m_heap->GetGPUDescriptorHandleForHeapStart(), static_cast<INT>(index),
                                             m_descriptorSize);
    }

    UINT DescriptorHeap::GetIndex(D3D12_CPU_DESCRIPTOR_HANDLE handle) const
    {
        return static_cast<UINT>((handle.ptr - m_heap->GetCPUDescriptorHandleForHeapStart().ptr) / m_descriptorSize);
    }

    void DescriptorHeap::Bind(ID3D12GraphicsCommandList* commandList) const
    {
        ID3D12DescriptorHeap* heap = m_heap.Get();
        commandList->SetDescriptorHeaps(1, &heap);
    }
}
