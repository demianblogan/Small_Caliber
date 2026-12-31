#pragma once

#include <glm/gtc/quaternion.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

namespace SmallCaliber::Gameplay
{
    // A round bale of hay that lies on its side. It rolls well across its axis and hardly slides along it, so one that is
    // pushed at its end turns first. A torn one falls flat on the ground. It is only seen and does not touch other things.
    struct RollingBale
    {
        float radius = 0.75f; // In meters
        float halfLength = 0.7f;

        glm::vec3 position{0.0f};         // Of the middle
        glm::vec2 velocity{0.0f};         // Along X and Z, in meters per second
        glm::vec3 axis{1.0f, 0.0f, 0.0f}; // Along the ground, with the length 1
        glm::quat rotation = glm::identity<glm::quat>();

        float tearing = 0.0f; // From 0 to 1, when all of the heap has fallen down
        bool isTorn = false;
        bool isResting = false;
    };

    // The height of the middle as a part of that of a whole bale.
    [[nodiscard]] float CalculateFlatness(const RollingBale& bale);

    // The direction has the length 1. Afterwards the bale moves there at least with this speed.
    void Push(RollingBale& bale, const glm::vec2& direction, float speed);

    // One tick. The floor is the height on which it rolls.
    void Roll(RollingBale& bale, float floorHeight, float seconds);
}
