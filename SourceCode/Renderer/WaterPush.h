#pragma once

#include <glm/vec2.hpp>

#include <cstdint>

namespace SmallCaliber::Renderer
{
    // Something pushes the surface of the water, see WaterSurface.
    //
    // Goes to the video card as it is: WaterSurface.hlsl has a twin with the same fields.
    struct WaterPush
    {
        glm::vec2 place{0.0f}; // Of its middle, X and Z
        float radius = 0.5f;   // In meters. It fades out softly behind it
        float speed = 0.0f;    // That the water gets in the middle, in meters per second, above 0 upwards
        float foam = 0.0f;     // That comes besides, from 0 to 1

        // 1 moves as much water around the middle into the other direction, 0 none.
        float balance = 0.0f;

        // The tick in which it happens, counted from the last frame.
        std::uint32_t tick = 0;
        float unused = 0.0f; // The size stays a multiple of 16 bytes, which video cards read faster
    };
}
