#pragma once

#include "Input/Binding.h"
#include "Input/Gamepad.h"
#include "Input/Keyboard.h"
#include "Input/Mouse.h"

namespace SmallCaliber::Input
{
    // The state of all devices. The window fills it, the game reads it.
    struct InputDevices
    {
        Keyboard keyboard;
        Mouse mouse;
        Gamepad gamepad;

        // True while the primary or the alternative button is held.
        [[nodiscard]] bool IsHeld(const Binding& binding) const;

        // For the moment the game stops receiving input: the release of what is held now may go to another window, and a
        // tank would drive on by itself.
        void ReleaseAll() noexcept;
    };
}
