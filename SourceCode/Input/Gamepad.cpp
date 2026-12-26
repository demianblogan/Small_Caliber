#include "Input/Gamepad.h"

#include <glm/geometric.hpp>

#include <algorithm>
#include <cassert>
#include <utility>

namespace SmallCaliber::Input
{
    bool Gamepad::IsButtonHeld(GamepadButton button) const
    {
        return heldButtons.test(std::to_underlying(button));
    }

    void Gamepad::Release() noexcept
    {
        leftStick = glm::vec2(0.0f);
        rightStick = glm::vec2(0.0f);
        heldButtons.reset();
    }

    glm::vec2 ApplyDeadZone(const glm::vec2& stick, float deadZone)
    {
        assert(deadZone >= 0.0f && deadZone < 1.0f);

        const float length = glm::length(stick);
        if (length <= deadZone)
            return glm::vec2(0.0f);

        // Many sticks reach farther than 1 on the diagonals.
        const float newLength = std::min((length - deadZone) / (1.0f - deadZone), 1.0f);

        return stick * (newLength / length);
    }
}
