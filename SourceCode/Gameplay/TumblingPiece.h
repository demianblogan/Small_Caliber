#pragma once

#include <glm/gtc/quaternion.hpp>
#include <glm/vec3.hpp>

namespace SmallCaliber::Gameplay
{
    // A box that flies through the air, hits the ground with its corners and comes to rest on one of its sides: a board of a
    // broken fence. The physics of the game knows only the ground plane, so this is done here. It is only seen and does not
    // touch other things.
    struct TumblingPiece
    {
        glm::vec3 halfSize{0.5f}; // In meters

        glm::vec3 position{0.0f}; // Of the middle
        glm::quat rotation = glm::identity<glm::quat>();
        glm::vec3 velocity{0.0f}; // In meters per second
        glm::vec3 spin{0.0f};     // The axis in the world; its length is the speed in radians per second

        float calmTime = 0.0f; // In seconds, how long it has hardly moved
        bool isResting = false;
    };

    // One tick. The floor is the height on which the piece comes to lie. A piece that begins below it comes up softly.
    void Tumble(TumblingPiece& piece, float floorHeight, float seconds);
}
