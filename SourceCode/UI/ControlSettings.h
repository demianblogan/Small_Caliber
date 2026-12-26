#pragma once

#include "Input/Gamepad.h"

namespace SmallCaliber::UI
{
    // What the player chooses about the devices.
    struct ControlSettings
    {
        static constexpr int MinDeadZone = 5; // Hardly any stick comes back closer to the middle than this
        static constexpr int MaxDeadZone = 60;

        // In percent of the full way of the stick, see Input::DeadZones.
        int leftDeadZone = 20;
        int rightDeadZone = 30; // Larger: a stick that is let go swings past the middle, which would turn the aim around

        bool operator==(const ControlSettings&) const = default;
    };

    [[nodiscard]] Input::DeadZones GetDeadZones(const ControlSettings& settings) noexcept;
}
