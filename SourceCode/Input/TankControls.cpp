#include "Input/TankControls.h"

#include <glm/geometric.hpp>

namespace SmallCaliber::Input
{
    namespace
    {
        // Opposite keys held together cancel each other.
        float ReadAxis(const InputDevices& devices, const Binding& negative, const Binding& positive)
        {
            float value = 0.0f;
            if (devices.IsHeld(negative))
                value -= 1.0f;
            if (devices.IsHeld(positive))
                value += 1.0f;

            return value;
        }
    }

    TankControls ReadTankControls(const InputDevices& devices, const TankBindings& bindings)
    {
        const glm::vec2 direction(ReadAxis(devices, bindings.moveLeft, bindings.moveRight),
                                  ReadAxis(devices, bindings.moveDown, bindings.moveUp));

        // Two keys together give a vector of length 1.41, which would make the tank faster diagonally. Normalizing makes
        // the length 1. A vector of zero length has no direction and cannot be normalized.
        const bool isMoving = direction != glm::vec2(0.0f);

        return TankControls{
            .moveDirection = isMoving ? glm::normalize(direction) : glm::vec2(0.0f),
            .aimPosition = devices.mouse.GetPosition(),
            .isFiring = devices.IsHeld(bindings.fire),
        };
    }
}
