#pragma once

#include <cstddef>
#include <cstdint>

namespace SmallCaliber::Input
{
    // A key by its place on the keyboard and not by its letter: WASD stay together on every keyboard layout, Russian and
    // French included. The values are the key codes of the USB standard. Only the keys that the game uses have names.
    enum class Key : std::uint16_t
    {
        A = 4,
        C = 6,
        D = 7,
        R = 21,
        S = 22,
        V = 25,
        W = 26,
        Y = 28,
        Z = 29,
        Number1 = 30, // Above the letters
        Number2 = 31,
        Number3 = 32,
        Enter = 40,
        Escape = 41,
        Tab = 43,
        Space = 44,
        Grave = 53, // Left of 1, with ~ or Ё on it
        F1 = 58,
        F5 = 62,
        Delete = 76,
        Right = 79, // The arrows
        Left = 80,
        Down = 81,
        Up = 82,
        LeftControl = 224,
        LeftShift = 225,
        RightControl = 228,
        RightShift = 229,
    };

    // All key codes are below this number.
    inline constexpr std::size_t KeyCount = 512;
}
