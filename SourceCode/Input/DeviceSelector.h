#pragma once

#include "Input/InputDevices.h"

#include <glm/vec2.hpp>

namespace SmallCaliber::Input
{
    enum class Device
    {
        KeyboardAndMouse,
        Gamepad,
    };

    // Finds out what the player uses at the moment. Whatever is touched takes over at once, without a setting.
    class DeviceSelector
    {
    public:
        // Called once per frame.
        void Update(const InputDevices& devices, const DeadZones& deadZones);

        [[nodiscard]] Device GetDevice() const noexcept;

    private:
        Device m_device = Device::KeyboardAndMouse;
        glm::vec2 m_mousePosition{0.0f}; // When the mouse was used last
    };
}
