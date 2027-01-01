#pragma once

#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

#include <array>
#include <cstdint>

namespace SmallCaliber::Renderer
{
    // Light that is no part of the world: it shows the player where to go and what to take. It does not light other things,
    // see Lamp.
    //
    // Goes to the video card as it is: Beacon.hlsl has a twin with the same fields.
    struct Beacon
    {
        // The numbers are the same in the shader.
        enum class Kind : std::uint32_t
        {
            Ring,    // A circle that lies flat, at any height
            Wall,    // A piece of a round wall of light that stands on such a circle
            Outline, // Goes around a box as the camera sees it
        };

        glm::vec3 position{0.0f}; // Of the middle, for a wall at its foot
        float radius = 1.0f;      // In meters. Not for an outline

        glm::vec3 color{1.0f}; // In linear numbers, may be brighter than 1
        float opacity = 1.0f;

        Kind kind = Kind::Ring;

        // How far the light reaches to both sides of its line, in meters. For an outline only outwards.
        float width = 0.15f;

        float fill = 0.0f; // The light inside, as a part of the one at the edge
        float line = 0.0f; // For an outline: from 0 to 1, a thin line that is almost white

        float height = 0.0f;              // Of a wall, in meters
        float startAngle = 0.0f;          // Where the piece of a wall begins and ends, in radians
        float endAngle = 0.0f;            //
        float time = 0.0f;                // In seconds: lets the light of a wall flow upwards
        float tear = 0.0f;                // From 0 to 1: a ring falls into pieces and is gone
        std::array<float, 3> unused = {}; // The size stays a multiple of 16 bytes, which video cards read faster

        // For an outline: from the middle of the box to the middles of three of its sides, in meters. The last numbers are
        // not needed.
        std::array<glm::vec4, 3> halfAxes{};
    };
}
