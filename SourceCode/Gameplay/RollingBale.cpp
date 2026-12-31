#include "Gameplay/RollingBale.h"

#include <glm/common.hpp>
#include <glm/geometric.hpp>

#include <algorithm>
#include <cmath>

namespace SmallCaliber::Gameplay
{
    namespace
    {
        constexpr glm::vec3 VerticalAxis(0.0f, 1.0f, 0.0f);

        // Turns the bale until its axis lies across the way.
        void TurnAcross(RollingBale& bale, const glm::vec3& way, float speed, float seconds)
        {
            constexpr float TurnPerMeter = 1.3f; // In radians
            constexpr float MaxTurnSpeed = 3.5f; // In radians per second

            glm::vec3 rollDirection = glm::cross(bale.axis, VerticalAxis);
            if (glm::dot(rollDirection, way) < 0.0f)
                rollDirection = -rollDirection;

            const float angle = std::asin(std::clamp(glm::cross(rollDirection, way).y, -1.0f, 1.0f));
            const float step = std::min(speed * TurnPerMeter, MaxTurnSpeed) * seconds;
            const glm::quat turn = glm::angleAxis(std::clamp(angle, -step, step), VerticalAxis);
            bale.axis = glm::normalize(turn * bale.axis);
            bale.rotation = glm::normalize(turn * bale.rotation);
        }
    }

    float CalculateFlatness(const RollingBale& bale)
    {
        constexpr float TornFlatness = 0.05f; // The heap is a part of its own

        return glm::mix(1.0f, TornFlatness, bale.tearing * bale.tearing); // Slow at first
    }

    void Push(RollingBale& bale, const glm::vec2& direction, float speed)
    {
        bale.velocity += direction * std::max(speed - glm::dot(bale.velocity, direction), 0.0f);
        bale.isResting = false;
    }

    void Roll(RollingBale& bale, float floorHeight, float seconds)
    {
        constexpr float RollingFriction = 0.35f; // Of the speed in a second, as an exponent
        constexpr float SlidingFriction = 3.5f;  // The same along the axis
        constexpr float TornFriction = 9.0f;
        constexpr float Braking = 0.9f;     // In meters per second, lost in each second
        constexpr float TearingTime = 0.3f; // In seconds
        constexpr float LiftSpeed = 1.5f;   // In meters per second, onto the floor
        constexpr float RestSpeed = 0.03f;

        if (bale.isResting)
            return;

        if (bale.isTorn)
            bale.tearing = std::min(bale.tearing + seconds / TearingTime, 1.0f);

        if (const float speed = glm::length(bale.velocity); speed > RestSpeed && !bale.isTorn)
            TurnAcross(bale, glm::vec3(bale.velocity.x, 0.0f, bale.velocity.y) / speed, speed, seconds);

        const glm::vec3 rollDirection = glm::cross(bale.axis, VerticalAxis);
        const glm::vec3 velocity(bale.velocity.x, 0.0f, bale.velocity.y);
        const float rollSpeed = glm::dot(velocity, rollDirection);
        const float slideSpeed = glm::dot(velocity, bale.axis);
        const float leftSpeed = std::max(
            std::abs(rollSpeed) * std::exp(-(bale.isTorn ? TornFriction : RollingFriction) * seconds) - Braking * seconds,
            0.0f);
        const float leftRollSpeed = std::copysign(leftSpeed, rollSpeed);
        const glm::vec3 left = rollDirection * leftRollSpeed + bale.axis * (slideSpeed * std::exp(-SlidingFriction * seconds));
        bale.velocity = glm::vec2(left.x, left.z);
        bale.position += left * seconds;
        if (!bale.isTorn)
            bale.rotation = glm::normalize(glm::angleAxis(leftRollSpeed / bale.radius * seconds, bale.axis) * bale.rotation);

        const float height = floorHeight + bale.radius * CalculateFlatness(bale);
        const float lift = height - bale.position.y;
        bale.position.y = lift > LiftSpeed * seconds ? bale.position.y + LiftSpeed * seconds : height;

        bale.isResting = glm::length(left) < RestSpeed && bale.position.y == height && (!bale.isTorn || bale.tearing == 1.0f);
    }
}
