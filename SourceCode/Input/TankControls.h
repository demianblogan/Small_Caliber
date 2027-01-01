#pragma once

#include "Input/Binding.h"
#include "Input/InputDevices.h"

#include <glm/vec2.hpp>

#include <optional>

namespace SmallCaliber::Input
{
    // What a player wants their tank to do. The tank sees only this and does not know which device it comes from.
    struct TankControls
    {
        // Where to drive on the screen: +X is right, +Y is up. The length is 1, or 0 to stand still. A stick also gives
        // lengths between them, for driving slowly.
        glm::vec2 moveDirection{0.0f};

        // The place in the picture that the player aims at: (0, 0) is the middle, (1, 1) the upper right corner. Never outside
        // the picture. Empty if the player aims with a stick.
        std::optional<glm::vec2> aimPlace;

        // The direction of the stick on the screen, seen from the tank. Zero to go on aiming where the player has aimed
        // before.
        glm::vec2 aimDirection{0.0f};

        bool isFiring = false;
        bool isTurningRound = false; // The front of the hull has to lead, also if the way goes to the side of the rear
    };

    // Which buttons do what. These are the values at the first start of the game, the player may change them all.
    struct TankBindings
    {
        Binding moveUp{.primary = Key::W, .alternative = std::nullopt};
        Binding moveDown{.primary = Key::S, .alternative = std::nullopt};
        Binding moveLeft{.primary = Key::A, .alternative = std::nullopt};
        Binding moveRight{.primary = Key::D, .alternative = std::nullopt};
        Binding fire{.primary = MouseButton::Left, .alternative = std::nullopt};
        Binding fireWithGamepad{.primary = GamepadButton::RightTrigger, .alternative = std::nullopt};
        Binding turnRound{.primary = Key::Space, .alternative = std::nullopt};
        Binding turnRoundWithGamepad{.primary = GamepadButton::LeftTrigger, .alternative = std::nullopt};
    };

    // For the keyboard and the mouse. The size of the window is in pixels, like the place of the mouse.
    [[nodiscard]] TankControls ReadTankControls(const InputDevices& devices, const TankBindings& bindings,
                                                const glm::vec2& windowSize);

    // For the gamepad: the left stick drives, the right one aims.
    [[nodiscard]] TankControls ReadGamepadControls(const InputDevices& devices, const TankBindings& bindings,
                                                   const DeadZones& deadZones);
}
