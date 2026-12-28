#pragma once

#include "Renderer/Scene.h"

#include <glm/mat4x4.hpp>
#include <glm/vec3.hpp>

#include <cstddef>
#include <vector>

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

    // Where a moving thing was one tick earlier. It is drawn between its last two places, so its movement is smooth at any
    // frame rate. Things without this component stand still.
    struct PreviousPlacement
    {
        glm::vec3 position{0.0f};
        float heading = 0.0f;
    };

    // Where the parts of a thing are, if they move by themselves: one matrix for every node of its model, relative to the
    // parent.
    struct Pose
    {
        std::vector<glm::mat4> nodeTransforms;
    };

    // For a thing that sometimes would hide something important. The nodes before the first one stay as they are.
    struct Transparency
    {
        float opacity = 1.0f; // 1 hides everything behind the thing
        std::size_t firstNode = 0;
    };

    // Marks a thing that is not drawn, although it still belongs to the level.
    struct Hidden
    {};

    // How a thing looks.
    struct Appearance
    {
        Renderer::ModelHandle model;
        glm::vec3 paintColor{1.0f}; // In linear numbers
        bool isThrowingShadow = true;
        float windBend = 0.0f; // See Renderer::SceneObject
    };
}
