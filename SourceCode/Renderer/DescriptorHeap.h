#pragma once

#include <directx/d3d12.h>
#include <wrl/client.h>

#include <expected>
#include <string>
#include <vector>

namespace SmallCaliber::Renderer
{
    // The one heap for everything that shaders read by index. A descriptor is a short note for the video card: where a
    // resource is and how to read it.
    class DescriptorHeap
    {
    public:
        [[nodiscard]] static std::expected<DescriptorHeap, std::string> Create(ID3D12Device* device);

        // Takes a free place and returns its index. Running out of places is a mistake in the program.
        [[nodiscard]] UINT Allocate();

        // The video card must be done with the descriptor.
        void Free(UINT index);

        // The processor writes a descriptor through the first handle, the video card finds it through the second.
        [[nodiscard]] D3D12_CPU_DESCRIPTOR_HANDLE GetCPUHandle(UINT index) const;
        [[nodiscard]] D3D12_GPU_DESCRIPTOR_HANDLE GetGPUHandle(UINT index) const;
        [[nodiscard]] UINT GetIndex(D3D12_CPU_DESCRIPTOR_HANDLE handle) const;

        // Lets the shaders of the command list use the heap.
        void Bind(ID3D12GraphicsCommandList* commandList) const;

    private:
        static constexpr UINT Capacity = 1024;

        DescriptorHeap(Microsoft::WRL::ComPtr<ID3D12DescriptorHeap> heap, UINT descriptorSize);

        Microsoft::WRL::ComPtr<ID3D12DescriptorHeap> m_heap;
        UINT m_descriptorSize;
        std::vector<UINT> m_freeIndices; // The next one is taken from the end
    };
}
