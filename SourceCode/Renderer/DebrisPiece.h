#pragma once

#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

#include <cstdint>

namespace SmallCaliber::Renderer
{
    // A small thing that flies through the air or lies on the ground.
    //
    // Goes to the video card as it is: Debris.hlsl has a twin with the same fields.
    struct DebrisPiece
    {
        // The numbers are the same in the shader.
        enum class Kind : std::uint32_t
        {
            Clod,       // A lump of earth or sand
            GrassShred, // A torn blade
            Leaf,       // Of a tree or a bush
            Drop,       // Of water
        };

        glm::vec3 position{0.0f}; // Of the middle
        float radius = 0.1f;      // In meters, for a shred half of its length
        glm::vec3 color{1.0f};    // In linear numbers
        float turn = 0.0f;        // In the picture, in radians

        // From 0 to 1, different for every piece: decides about the shape of a clod.
        float seed = 0.0f;
        Kind kind = Kind::Clod;
        glm::vec2 unused{0.0f}; // The size stays a multiple of 16 bytes, which video cards read faster
    };
}
