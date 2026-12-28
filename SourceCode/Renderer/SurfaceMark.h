#pragma once

#include <glm/vec2.hpp>

#include <cstdint>

namespace SmallCaliber::Renderer
{
    // Something flat that lies on the water or on the ground for a while.
    //
    // Goes to the video card as it is: SurfaceMark.hlsl has a twin with the same fields.
    struct SurfaceMark
    {
        // The numbers are the same in the shader.
        enum class Kind : std::uint32_t
        {
            Foam,      // A white patch on the water
            Wave,      // A ring that runs over the water
            WetGround, // Dark earth that dries. Not seen in the water
        };

        glm::vec2 place{0.0f};    // Of the middle, X and Z
        glm::vec2 halfSize{1.0f}; // To the right and along the heading, in meters
        float heading = 0.0f;     // In radians, see World::Placement
        float opacity = 1.0f;

        // From 0 to 1, different for every mark: decides about its uneven shape.
        float seed = 0.0f;

        // The part of its life that is over. With it foam and wet ground fall into pieces.
        float age = 0.0f;
        Kind kind = Kind::Foam;
        float unused[3] = {}; // The size stays a multiple of 16 bytes, which video cards read faster
    };
}
