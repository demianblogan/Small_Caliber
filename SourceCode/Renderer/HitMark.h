#pragma once

#include <glm/vec3.hpp>

#include <cstdint>

namespace SmallCaliber::Renderer
{
    // A dent that a shell has left in a model: torn metal without paint, and soot around it.
    //
    // Goes to the video card as it is: Lighting.hlsli has a twin with the same fields.
    struct HitMark
    {
        glm::vec3 position{0.0f}; // In the space of the node, so the mark moves with it
        float radius = 0.2f;      // Of the torn metal, in meters. The soot reaches farther

        std::uint32_t node = 0; // Of the model. The mark is only seen on this one
        float seed = 0.0f;      // From 0 to 1, different for every mark: decides about its shape
        float burnt = 0.0f;     // 1 if a fire has come out of it: black all around, and nothing shines
        float unused = 0.0f;    // The size stays a multiple of 16 bytes, which video cards read faster
    };
}
