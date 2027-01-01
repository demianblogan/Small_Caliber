#pragma once

#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

#include <array>
#include <cstddef>

namespace SmallCaliber::Renderer
{
    // A fire that stands at a place and burns on. It is no picture: for every pixel the video card goes through the burning
    // gas, which rises and tears into tongues. It does not light other things, see Lamp.
    //
    // Goes to the video card as it is: Flame.hlsli has a twin with the same fields.
    struct Flame
    {
        glm::vec3 position{0.0f}; // Of the middle of its foot
        float height = 1.0f;      // In meters
        float radius = 0.4f;      // Of its foot, in meters
        float strength = 1.0f;    // From 0, when it has gone out, to 1
        float seed = 0.0f;        // From 0 to 1, different for every fire
        float unused = 0.0f;      // The size stays a multiple of 16 bytes, which video cards read faster

        // Where the gas has got to on its way up, in meters along the ground from the foot. The first one is at the foot, the
        // last one at SpineReach heights.
        static constexpr std::size_t SpineCount = 8;
        static constexpr float SpineReach = 1.2f;
        std::array<glm::vec2, SpineCount> spine{};
    };
}
