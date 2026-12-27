#pragma once

#include <glm/vec3.hpp>

namespace SmallCaliber::Gameplay
{
    // A component of everything that moves: where it stands when the level begins. See World::Placement.
    struct StartPlace
    {
        glm::vec3 position{0.0f};
        float heading = 0.0f;
    };
}
