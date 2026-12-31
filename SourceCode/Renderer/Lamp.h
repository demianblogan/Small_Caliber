#pragma once

#include <glm/vec3.hpp>

namespace SmallCaliber::Renderer
{
    // Something small that lights the things around it, such as the flash of a gun. It throws no shadows.
    struct Lamp
    {
        glm::vec3 position{0.0f};
        glm::vec3 color{1.0f}; // In linear numbers, with the brightness: the light one meter away
    };
}
