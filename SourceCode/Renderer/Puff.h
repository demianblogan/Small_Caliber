#pragma once

#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

namespace SmallCaliber::Renderer
{
    // A soft ball of dust or smoke that takes the light of the scene. Many of them that overlap look like a cloud.
    //
    // Goes to the video card as it is: Puff.hlsl has a twin with the same fields.
    struct Puff
    {
        glm::vec3 position{0.0f}; // Of the middle
        float radius = 0.5f;      // In meters
        glm::vec3 color{1.0f};    // In linear numbers
        float opacity = 1.0f;

        // From 0 to 1, different for every puff: decides about its lumps.
        float seed = 0.0f;

        // The part of its life that is over. An old puff frays out from its edge.
        float age = 0.0f;
        glm::vec2 unused{0.0f}; // The size stays a multiple of 16 bytes, which video cards read faster
    };
}
