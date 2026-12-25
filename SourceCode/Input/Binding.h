#pragma once

#include "Input/Key.h"
#include "Input/Mouse.h"

#include <optional>
#include <variant>

namespace SmallCaliber::Input
{
    // Anything on the keyboard or the mouse that can be held.
    using Button = std::variant<Key, MouseButton>;

    // The buttons of one action. The player changes them in the settings; either may be empty, and both work equally.
    struct Binding
    {
        std::optional<Button> primary;
        std::optional<Button> alternative;

        bool operator==(const Binding&) const = default;
    };
}
