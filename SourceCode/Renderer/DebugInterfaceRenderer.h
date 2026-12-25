#pragma once

#include "Renderer/DescriptorHeap.h"

#include <directx/d3d12.h>

#include <expected>
#include <memory>
#include <string>

namespace SmallCaliber::Renderer
{
    // Draws the windows of Dear ImGui. Platform::DebugInterface must exist as long as this object.
    class DebugInterfaceRenderer
    {
    public:
        // The descriptor heap must stay where it is and live longer: the library keeps its address. The format is the one
        // of the view that is drawn into.
        [[nodiscard]] static std::expected<std::unique_ptr<DebugInterfaceRenderer>, std::string> Create(
            ID3D12Device* device, ID3D12CommandQueue* commandQueue, DescriptorHeap& descriptorHeap, int framesInFlight,
            DXGI_FORMAT renderTargetFormat);

        DebugInterfaceRenderer(const DebugInterfaceRenderer&) = delete;
        DebugInterfaceRenderer& operator=(const DebugInterfaceRenderer&) = delete;

        // The video card must be done with everything drawn here.
        ~DebugInterfaceRenderer();

        // Ends the frame of the library and draws it. The descriptor heap and the render target must be bound.
        void Draw(ID3D12GraphicsCommandList* commandList) const;

    private:
        DebugInterfaceRenderer() = default;
    };
}
