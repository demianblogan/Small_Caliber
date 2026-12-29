#pragma once

#include <glm/vec2.hpp>

namespace SmallCaliber::Core
{
    // The shortest turn from one direction to another, in radians: from -pi to pi, positive is counter-clockwise. The
    // directions may be any numbers, also after many full turns.
    [[nodiscard]] float CalculateTurn(float from, float to) noexcept;

    // Turns a way along X and Z by an angle in radians, counter-clockwise when seen from above: from +X to -Z.
    [[nodiscard]] glm::vec2 TurnOnGround(glm::vec2 way, float angle) noexcept;
}
