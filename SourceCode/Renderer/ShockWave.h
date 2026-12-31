#pragma once

#include <glm/vec2.hpp>

namespace SmallCaliber::Renderer
{
    // A ring that runs outwards over the ground and bends the grass and the leaves. See ShockWave.hlsli.
    struct ShockWave
    {
        glm::vec2 place{0.0f}; // Of its middle, X and Z
        float age = 0.0f;      // In seconds
        float power = 1.0f;    // 1 for the explosion of a shell
    };
}
