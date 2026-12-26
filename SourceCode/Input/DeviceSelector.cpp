#include "Input/DeviceSelector.h"

#include <glm/geometric.hpp>

namespace SmallCaliber::Input
{
    namespace
    {
        bool IsUsed(const Gamepad& gamepad, const DeadZones& deadZones)
        {
            return glm::length(gamepad.leftStick) > deadZones.left || glm::length(gamepad.rightStick) > deadZones.right ||
                   gamepad.heldButtons.any();
        }
    }

    void DeviceSelector::Update(const InputDevices& devices, const DeadZones& deadZones)
    {
        // In pixels. A table that is pushed moves the mouse a little, too.
        constexpr float MinMouseWay = 10.0f;

        const bool isButtonHeld = devices.keyboard.IsAnyKeyHeld() || devices.mouse.IsAnyButtonHeld();
        const float mouseWay = glm::distance(devices.mouse.GetPosition(), m_mousePosition);
        const bool isGamepadUsed = devices.gamepad.isConnected && IsUsed(devices.gamepad, deadZones);

        // If both are used together, the keyboard and the mouse win. Otherwise the device would change in every frame.
        if (isButtonHeld || mouseWay > MinMouseWay || !devices.gamepad.isConnected)
        {
            m_device = Device::KeyboardAndMouse;
            m_mousePosition = devices.mouse.GetPosition();
        }
        else if (isGamepadUsed)
        {
            m_device = Device::Gamepad;
        }
    }

    Device DeviceSelector::GetDevice() const noexcept
    {
        return m_device;
    }
}
