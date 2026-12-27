#pragma once

#include "Platform/DisplayResolutions.h"
#include "Renderer/UpscalerFrame.h"

#include <directx/d3d12.h>

#include <expected>
#include <memory>
#include <string>

namespace SmallCaliber::Renderer
{
    // FSR of AMD: puts the last pictures together like our TAA, and can make a larger picture out of a smaller scene. The
    // library itself takes the best version for the video card: with machine learning on newer Radeon cards, FSR 3 on others.
    class FSRUpscaler
    {
    public:
        // Loads the library from the folder FSR next to the game. The scene may be as large as the picture, but not larger.
        [[nodiscard]] static std::expected<FSRUpscaler, std::string> Create(ID3D12Device* device,
                                                                            Platform::WindowSize sceneSize,
                                                                            Platform::WindowSize pictureSize);

        FSRUpscaler(const FSRUpscaler&) = delete;
        FSRUpscaler& operator=(const FSRUpscaler&) = delete;

        FSRUpscaler(FSRUpscaler&& other) noexcept;
        FSRUpscaler& operator=(FSRUpscaler&& other) noexcept;

        // The video card must be done with all frames.
        ~FSRUpscaler();

        // Afterwards the command list has another descriptor heap and another pipeline.
        [[nodiscard]] std::expected<void, std::string> Record(ID3D12GraphicsCommandList* commandList,
                                                              const UpscalerFrame& frame);

    private:
        // Defined in the .cpp, so that the headers of AMD are seen only there.
        struct State;

        explicit FSRUpscaler(std::unique_ptr<State> state) noexcept;

        std::unique_ptr<State> m_state;
    };
}
