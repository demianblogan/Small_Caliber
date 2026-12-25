#pragma once

#include "Input/Binding.h"
#include "Input/InputDevices.h"

#include <glm/vec2.hpp>

namespace SmallCaliber::Input
{
    // What a player wants their tank to do. The tank sees only this and does not know which device it comes from.
    struct TankControls
    {
        // Where to drive on the screen: +X is right, +Y is up. The length is 1, or 0 to stand still.
        glm::vec2 moveDirection{0.0f};

        // The point the turret looks at, in pixels from the upper left corner of the window, Y points down.
        glm::vec2 aimPosition{0.0f};

        bool isFiring = false;
    };

    // Which buttons do what. These are the values at the first start of the game, the player may change them all.
    struct TankBindings
    {
        Binding moveUp{.primary = Key::W, .alternative = std::nullopt};
        Binding moveDown{.primary = Key::S, .alternative = std::nullopt};
        Binding moveLeft{.primary = Key::A, .alternative = std::nullopt};
        Binding moveRight{.primary = Key::D, .alternative = std::nullopt};
        Binding fire{.primary = MouseButton::Left, .alternative = std::nullopt};
    };

    [[nodiscard]] TankControls ReadTankControls(const InputDevices& devices, const TankBindings& bindings);
}
