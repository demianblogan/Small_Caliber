#pragma once

#include <glm/gtc/quaternion.hpp>
#include <glm/vec3.hpp>

namespace SmallCaliber::Gameplay
{
    // A barrel that a tank has hit: it falls on its side, rolls away and comes to rest. One that gets under a tank is pressed
    // flat. It is only seen and does not touch other things.
    struct RollingBarrel
    {
        float radius = 0.3f; // In meters
        float halfLength = 0.5f;

        glm::vec3 position{0.0f}; // Of the middle
        glm::vec3 velocity{0.0f}; // In meters per second

        glm::vec3 rollDirection{0.0f, 0.0f, -1.0f}; // Length 1, along the ground
        glm::quat startRotation = glm::identity<glm::quat>();
        float hop = 0.0f;       // In meters, how high it flies
        float tipping = 0.0f;   // From 0, when it stands, to 1, when it lies
        float rollAngle = 0.0f; // In radians
        float flatness = 1.0f;  // Its height as a part of that of a round one

        bool isCrushed = false;
        bool isResting = false;
    };

    [[nodiscard]] glm::quat CalculateRotation(const RollingBarrel& barrel);

    // One tick. The floor is the height on which it rolls.
    void Roll(RollingBarrel& barrel, float floorHeight, float seconds);
}
