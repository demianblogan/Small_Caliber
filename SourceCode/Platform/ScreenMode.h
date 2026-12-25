#pragma once

#include <array>
#include <string_view>

namespace SmallCaliber::Platform
{
    // There is no exclusive full screen: with Direct3D 12 it is not faster than a window without a border over the whole
    // screen, but slower to leave.
    enum class ScreenMode
    {
        Windowed,
        Borderless,
    };

    // In the order of the values.
    inline constexpr std::array<std::string_view, 2> ScreenModeNames{"Windowed", "Borderless"};
}
