#include "Gameplay/RollingBarrel.h"

#include <glm/geometric.hpp>

#include <algorithm>
#include <cmath>
#include <numbers>

namespace SmallCaliber::Gameplay
{
    namespace
    {
        constexpr float QuarterTurn = 0.5f * std::numbers::pi_v<float>;
        constexpr glm::vec3 VerticalAxis(0.0f, 1.0f, 0.0f);
    }

    glm::quat CalculateRotation(const RollingBarrel& barrel)
    {
        // It falls to the side, so that it can roll on from there.
        const glm::vec3 rollAxis = glm::cross(VerticalAxis, barrel.rollDirection);

        return glm::angleAxis(barrel.rollAngle, rollAxis) *
               glm::angleAxis(barrel.tipping * QuarterTurn, barrel.rollDirection) * barrel.startRotation;
    }

    void Roll(RollingBarrel& barrel, float floorHeight, float seconds)
    {
        constexpr float TippingTime = 0.40f; // In seconds
        constexpr float Gravity = 9.8f;
        constexpr float HopShare = 0.3f; // Of the speed downwards
        constexpr float MinHopSpeed = 0.8f;
        constexpr float RollingFriction = 0.7f;  // Of the speed in a second, as an exponent
        constexpr float SlidingFriction = 4.0f;  // The same across the way it rolls
        constexpr float CrushedFriction = 12.0f; // The same under a tank
        constexpr float Braking = 0.6f;          // In meters per second, lost in each second
        constexpr float CrushedFlatness = 0.36f;
        constexpr float CrushTime = 0.12f; // In seconds
        constexpr float RestSpeed = 0.03f;

        if (barrel.isResting)
            return;

        barrel.tipping = std::min(barrel.tipping + seconds / TippingTime, 1.0f);
        if (barrel.isCrushed)
            barrel.flatness = std::max(barrel.flatness - (1.0f - CrushedFlatness) * seconds / CrushTime, CrushedFlatness);

        // Along the ground
        const glm::vec3 ground(barrel.velocity.x, 0.0f, barrel.velocity.z);
        const float rollSpeed = glm::dot(ground, barrel.rollDirection);
        const glm::vec3 sliding = ground - barrel.rollDirection * rollSpeed;
        float leftSpeed = std::abs(rollSpeed) * std::exp(-(barrel.isCrushed ? CrushedFriction : RollingFriction) * seconds);
        leftSpeed = std::max(leftSpeed - Braking * seconds, 0.0f);
        const glm::vec3 left =
            barrel.rollDirection * std::copysign(leftSpeed, rollSpeed) + sliding * std::exp(-SlidingFriction * seconds);
        barrel.position += left * seconds;
        if (!barrel.isCrushed)
            barrel.rollAngle += std::copysign(leftSpeed, rollSpeed) / barrel.radius * barrel.tipping * seconds;

        // Up and down
        float fall = barrel.velocity.y - Gravity * seconds;
        barrel.hop += fall * seconds;
        if (barrel.hop <= 0.0f)
        {
            barrel.hop = 0.0f;
            fall = fall < -MinHopSpeed && !barrel.isCrushed ? -fall * HopShare : 0.0f;
        }
        barrel.velocity = glm::vec3(left.x, fall, left.z);

        const float angle = barrel.tipping * QuarterTurn;
        const float support = barrel.halfLength * std::cos(angle) + barrel.radius * std::sin(angle);
        barrel.position.y = floorHeight + barrel.hop + support * barrel.flatness;

        const bool isShapeFinal = barrel.tipping == 1.0f && (!barrel.isCrushed || barrel.flatness == CrushedFlatness);
        barrel.isResting = isShapeFinal && barrel.hop == 0.0f && fall == 0.0f && glm::length(left) < RestSpeed;
    }
}
