#pragma once

#include <array>
#include <string_view>

namespace SmallCaliber::UI
{
    // How much is shown about the speed of the game.
    enum class PerformanceDisplay
    {
        Off,
        FPSOnly,
        Detailed,
    };

    // In the order of the values.
    inline constexpr std::array<std::string_view, 3> PerformanceDisplayNames{"Off", "FPS Only", "Detailed"};

    // What the player and the developer choose about the picture.
    struct DisplaySettings
    {
        PerformanceDisplay performanceDisplay = PerformanceDisplay::Off;

        // The size of the developer console in percent. Multiplies the scale that is set in Windows.
        int consoleScale = 100;
    };
}
