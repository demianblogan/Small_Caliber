#pragma once

#include <glm/mat4x4.hpp>
#include <glm/vec4.hpp>

namespace SmallCaliber::Renderer
{
    // What the program gives to the shaders. Every struct has a twin with the same name and the same fields in HLSL.

    struct ObjectConstants
    {
        // Takes a point of the mesh to its place in the world.
        glm::mat4 world{1.0f};

        // In linear numbers.
        glm::vec4 color{1.0f};
    };

    struct CameraConstants
    {
        // Takes a point of the world to its place in the picture.
        glm::mat4 viewProjection{1.0f};
    };
}
