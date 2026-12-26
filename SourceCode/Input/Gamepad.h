#pragma once

#include <glm/vec2.hpp>

#include <bitset>
#include <cstddef>
#include <cstdint>

namespace SmallCaliber::Input
{
    // A button by its place on the gamepad and not by what is printed on it, which differs between the makers. The values are
    // those of SDL. Only the buttons that the game uses have names.
    enum class GamepadButton : std::uint8_t
    {
        // SDL counts the triggers as axes. The game wants to know only whether they are pressed, so they have numbers here
        // that no button of SDL has.
        LeftTrigger = 62,
        RightTrigger = 63,
    };

    // All numbers of buttons are below this one.
    inline constexpr std::size_t GamepadButtonCount = 64;

    // Remembers how a gamepad is held at the moment.
    struct Gamepad
    {
        bool isConnected = false;

        // As the gamepad reports them: from -1 to 1, X points right and Y up. A stick that nobody touches is rarely exactly in
        // the middle, see ApplyDeadZone().
        glm::vec2 leftStick{0.0f};
        glm::vec2 rightStick{0.0f};

        std::bitset<GamepadButtonCount> heldButtons;

        [[nodiscard]] bool IsButtonHeld(GamepadButton button) const;

        // As if nobody touched it.
        void Release() noexcept;
    };

    // How far a stick has to be moved before the game notices it, as a part of its full way.
    struct DeadZones
    {
        float left = 0.2f;

        // Larger: when a stick is let go, it swings a little past the middle, which would turn the aim around.
        float right = 0.3f;
    };

    // Returns zero inside of the dead zone. From its edge on, the length grows smoothly from 0 to 1, so the stick still gives
    // every speed. The direction stays, and the length is never more than 1.
    [[nodiscard]] glm::vec2 ApplyDeadZone(const glm::vec2& stick, float deadZone);
}
