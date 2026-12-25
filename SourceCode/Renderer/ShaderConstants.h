#pragma once

#include <glm/mat4x4.hpp>
#include <glm/vec3.hpp>

#include <cstdint>

namespace SmallCaliber::Renderer
{
    // What the program gives to the shaders. Every struct has a twin with the same name and the same fields in HLSL.

    struct ObjectConstants
    {
        // Takes a point of the mesh to its place in the world.
        glm::mat4 world{1.0f};

        // The color of the player, in linear numbers.
        glm::vec3 paintColor{1.0f};

        // Places in the descriptor heap.
        std::uint32_t colorTexture = 0;
        std::uint32_t surfaceTexture = 0;
        std::uint32_t normalTexture = 0;
    };

    struct CameraConstants
    {
        // Takes a point of the world to its place in the picture.
        glm::mat4 viewProjection{1.0f};
        glm::vec3 position{0.0f};
    };
}
