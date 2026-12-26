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
        D = 7,
        S = 22,
        W = 26,
        Grave = 53, // Left of 1, with ~ or Ё on it
        F1 = 58,
    };

    // All key codes are below this number.
    inline constexpr std::size_t KeyCount = 512;
}
