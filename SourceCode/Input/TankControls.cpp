#include "Input/TankControls.h"

#include <glm/common.hpp>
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

        glm::vec2 FindPlaceInPicture(const glm::vec2& pixel, const glm::vec2& windowSize)
        {
            // A minimized window has no size.
            const glm::vec2 part = pixel / glm::max(windowSize, glm::vec2(1.0f));

            // While a button is held, the mouse is followed outside the window, too.
            return glm::clamp(glm::vec2(part.x * 2.0f - 1.0f, 1.0f - part.y * 2.0f), -1.0f, 1.0f);
        }
    }

    TankControls ReadTankControls(const InputDevices& devices, const TankBindings& bindings, const glm::vec2& windowSize)
    {
        const glm::vec2 direction(ReadAxis(devices, bindings.moveLeft, bindings.moveRight),
                                  ReadAxis(devices, bindings.moveDown, bindings.moveUp));

        // Two keys together give a vector of length 1.41, which would make the tank faster diagonally. Normalizing makes
        // the length 1. A vector of zero length has no direction and cannot be normalized.
        const bool isMoving = direction != glm::vec2(0.0f);

        return TankControls{
            .moveDirection = isMoving ? glm::normalize(direction) : glm::vec2(0.0f),
            .aimPlace = FindPlaceInPicture(devices.mouse.GetPosition(), windowSize),
            .aimDirection = glm::vec2(0.0f),
            .isFiring = devices.IsHeld(bindings.fire),
            .isTurningToAim = devices.IsHeld(bindings.turnToAim),
        };
    }

    TankControls ReadGamepadControls(const InputDevices& devices, const TankBindings& bindings, const DeadZones& deadZones)
    {
        return TankControls{
            .moveDirection = ApplyDeadZone(devices.gamepad.leftStick, deadZones.left),
            .aimPlace = std::nullopt,
            .aimDirection = ApplyDeadZone(devices.gamepad.rightStick, deadZones.right),
            .isFiring = devices.IsHeld(bindings.fireWithGamepad),
            .isTurningToAim = devices.IsHeld(bindings.turnToAimWithGamepad),
        };
    }
}
