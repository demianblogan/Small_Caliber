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

        // The place in the picture that the player aims at: (0, 0) is the middle, (1, 1) the upper right corner. Never outside
        // the picture.
        glm::vec2 aimPlace{0.0f};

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

    // The size of the window is in pixels, like the place of the mouse.
    [[nodiscard]] TankControls ReadTankControls(const InputDevices& devices, const TankBindings& bindings,
                                                const glm::vec2& windowSize);
}
