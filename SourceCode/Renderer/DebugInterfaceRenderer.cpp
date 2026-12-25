#include "Renderer/DebugInterfaceRenderer.h"

#include <imgui.h>
#include <imgui_impl_dx12.h>

namespace SmallCaliber::Renderer
{
    namespace
    {
        // The library asks for a place in our descriptor heap for each of its textures, such as the letters of a font.
        void AllocateDescriptor(ImGui_ImplDX12_InitInfo* info, D3D12_CPU_DESCRIPTOR_HANDLE* cpuHandle,
                                D3D12_GPU_DESCRIPTOR_HANDLE* gpuHandle)
        {
            DescriptorHeap& heap = *static_cast<DescriptorHeap*>(info->UserData);
            const UINT index = heap.Allocate();
            *cpuHandle = heap.GetCPUHandle(index);
            *gpuHandle = heap.GetGPUHandle(index);
        }

        void FreeDescriptor(ImGui_ImplDX12_InitInfo* info, D3D12_CPU_DESCRIPTOR_HANDLE cpuHandle, D3D12_GPU_DESCRIPTOR_HANDLE)
        {
            DescriptorHeap& heap = *static_cast<DescriptorHeap*>(info->UserData);
            heap.Free(heap.GetIndex(cpuHandle));
        }
    }

    std::expected<std::unique_ptr<DebugInterfaceRenderer>, std::string> DebugInterfaceRenderer::Create(
        ID3D12Device* device, ID3D12CommandQueue* commandQueue, DescriptorHeap& descriptorHeap, int framesInFlight,
        DXGI_FORMAT renderTargetFormat)
    {
        ImGui_ImplDX12_InitInfo info;
        info.Device = device;
        info.CommandQueue = commandQueue;
        info.NumFramesInFlight = framesInFlight;
        info.RTVFormat = renderTargetFormat;
        info.UserData = &descriptorHeap;
        info.SrvDescriptorAllocFn = AllocateDescriptor;
        info.SrvDescriptorFreeFn = FreeDescriptor;
        if (!ImGui_ImplDX12_Init(&info))
            return std::unexpected("Dear ImGui could not be connected to the renderer");

        return std::unique_ptr<DebugInterfaceRenderer>(new DebugInterfaceRenderer());
    }

    DebugInterfaceRenderer::~DebugInterfaceRenderer()
    {
        ImGui_ImplDX12_Shutdown();
    }

    void DebugInterfaceRenderer::Draw(ID3D12GraphicsCommandList* commandList) const
    {
        // Creates the pipeline of the library in the first frame.
        ImGui_ImplDX12_NewFrame();

        ImGui::Render();
        ImGui_ImplDX12_RenderDrawData(ImGui::GetDrawData(), commandList);
    }
}
