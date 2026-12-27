#pragma once

#include "Platform/DisplayResolutions.h"

#include <directx/d3d12.h>
#include <glm/vec2.hpp>

namespace SmallCaliber::Renderer
{
    // What FSR and DLSS need to know about a frame.
    struct UpscalerFrame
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
}
