#pragma once

#include <glm/vec3.hpp>

#include <cstdint>

namespace SmallCaliber::Renderer
{
    // Something that gives light by itself and is seen through, such as the tail of a shell or a flame. It does not light
    // other things, see Lamp.
    //
    // Goes to the video card as it is: Glow.hlsl has a twin with the same fields.
    struct Glow
    {
        // The numbers are the same in the shader.
        enum class Kind : std::uint32_t
        {
            Ball,   // Soft and round
            Tail,   // A streak that is bright and wide at the end to which it points
            Tongue, // A flame that comes out of something: bright at its root, with a tip
            Fire,   // A burning lump that becomes dark with its age. Its colors do not depend on the color of the glow
        };

        glm::vec3 position{0.0f}; // Of the middle
        float halfLength = 0.5f;  // In meters

        // Where a streak or a tongue points to, with the length 1. The others do not need it.
        glm::vec3 direction{0.0f, 0.0f, -1.0f};
        float halfWidth = 0.5f;

        glm::vec3 color{1.0f}; // In linear numbers, may be brighter than 1
        float opacity = 1.0f;

        Kind kind = Kind::Ball;

        // From 0 to 1, different for every piece of fire: decides about its lumps.
        float seed = 0.0f;

        float age = 0.0f;    // The part of its life that is over
        float unused = 0.0f; // The size stays a multiple of 16 bytes, which video cards read faster
    };
}
