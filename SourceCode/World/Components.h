#pragma once

#include "Renderer/Scene.h"

#include <glm/vec3.hpp>

namespace SmallCaliber::World
{
    // What the things of a level consist of. A component is plain data; functions that work with all entities of a kind
    // do the rest.

    // Where a thing is. Lengths are in meters.
    struct Placement
    {
        glm::vec3 position{0.0f};

        // The turn around the vertical axis in radians, counter-clockwise when seen from above. At 0 the thing faces -Z,
        // which is up on the screen.
        float heading = 0.0f;

        glm::vec3 scale{1.0f};
    };

    // How a thing looks.
    struct Appearance
    {
        Renderer::ModelHandle model;
        glm::vec3 paintColor{1.0f}; // In linear numbers
    };
}
