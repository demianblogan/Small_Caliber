#pragma once

#include "Platform/DisplayResolutions.h"

#include <directx/d3d12.h>
#include <glm/vec2.hpp>

#include <expected>
#include <memory>
#include <string>

namespace SmallCaliber::Renderer
{
    // What FSR needs to know about a frame.
    struct FSRFrame
    {
        // As large as the scene. Compute shaders must be able to read them.
        ID3D12Resource* color = nullptr;
        ID3D12Resource* depth = nullptr;
        ID3D12Resource* motion = nullptr; // See Motion.hlsl

        // As large as the picture. Compute shaders must be able to write it.
        ID3D12Resource* output = nullptr;

        Platform::WindowSize sceneSize;

        // The result of CalculateJitter().
        glm::vec2 jitter{0.0f};

        float millisecondsSinceLastFrame = 0.0f;

        // Of the camera, see Camera.
        float nearDistance = 0.0f;
        float farDistance = 0.0f;
        float verticalFieldOfView = 0.0f;

        // The frame has nothing to do with the one before.
        bool isFirst = false;
    };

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
        [[nodiscard]] std::expected<void, std::string> Record(ID3D12GraphicsCommandList* commandList, const FSRFrame& frame);

    private:
        // Defined in the .cpp, so that the headers of AMD are seen only there.
        struct State;

        explicit FSRUpscaler(std::unique_ptr<State> state) noexcept;

        std::unique_ptr<State> m_state;
    };
}
