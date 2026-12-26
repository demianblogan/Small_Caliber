#pragma once

#include "Input/Gamepad.h"
#include "Input/Key.h"
#include "Input/Mouse.h"

#include <optional>
#include <variant>

namespace SmallCaliber::Input
{
    // Anything on a device that can be held.
    using Button = std::variant<Key, MouseButton, GamepadButton>;

    // The buttons of one action. The player changes them in the settings; either may be empty, and both work equally.
    struct Binding
    {
        std::optional<Button> primary;
        std::optional<Button> alternative;

        bool operator==(const Binding&) const = default;
    };
}
