#pragma once

#include <glm/vec3.hpp>

namespace SmallCaliber::Renderer
{
    // Something that gives light by itself and is seen through, such as the tail of a shell. It does not light other things.
    //
    // Goes to the video card as it is: Glow.hlsl has a twin with the same fields.
    struct Glow
    {
        glm::vec3 position{0.0f}; // Of the middle
        float halfLength = 0.5f;  // In meters

        // A streak that is bright and wide at the end to which it points, with the length 1. Zero for a round glow.
        glm::vec3 direction{0.0f};
        float halfWidth = 0.5f;

        glm::vec3 color{1.0f}; // In linear numbers, may be brighter than 1
        float opacity = 1.0f;
    };
}
