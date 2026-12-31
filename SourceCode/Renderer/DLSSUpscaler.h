#pragma once

#include "Platform/DisplayResolutions.h"
#include "Renderer/DLSSPreset.h"
#include "Renderer/UpscalerFrame.h"

#include <directx/d3d12.h>
#include <dxgi1_6.h>

#include <expected>
#include <memory>
#include <string>

namespace SmallCaliber::Renderer
{
    // DLSS of NVIDIA: puts the last pictures together like our TAA, but with a neural network, and can make a larger picture
    // out of a smaller scene. Works only on GeForce RTX cards.
    class DLSSUpscaler
    {
    public:
        // Asks the driver, without starting anything. An error says why DLSS certainly cannot work here. Without one, only
        // Create() shows whether it does.
        [[nodiscard]] static std::expected<void, std::string> CheckVideoCard(IDXGIFactory6* factory, ID3D12Device* device);

        // Takes a noticeable moment. The library is looked for in the folder DLSS next to the game.
        [[nodiscard]] static std::expected<DLSSUpscaler, std::string> Create(ID3D12Device* device);

        DLSSUpscaler(const DLSSUpscaler&) = delete;
        DLSSUpscaler& operator=(const DLSSUpscaler&) = delete;

        DLSSUpscaler(DLSSUpscaler&& other) noexcept;
        DLSSUpscaler& operator=(DLSSUpscaler&& other) noexcept;

        // The video card must be done with all frames.
        ~DLSSUpscaler();

        // Must be called before Record(). The video card must be done with all frames. Returns how large the scene has to be.
        [[nodiscard]] std::expected<Platform::WindowSize, std::string> SetPreset(DLSSPreset preset, DLSSModel model,
                                                                                 Platform::WindowSize pictureSize);

        // While DLSS is not used. The video card must be done with all frames.
        void ReleaseMemory() noexcept;

        // Afterwards the command list has another descriptor heap and another pipeline.
        [[nodiscard]] std::expected<void, std::string> Record(ID3D12GraphicsCommandList* commandList,
                                                              const UpscalerFrame& frame);

    private:
        // Defined in the .cpp, so that the headers of NVIDIA are seen only there.
        struct State;

        explicit DLSSUpscaler(std::unique_ptr<State> state) noexcept;

        std::unique_ptr<State> m_state;
    };
}
