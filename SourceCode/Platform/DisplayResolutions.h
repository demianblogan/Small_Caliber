#pragma once

#include <span>
#include <vector>

namespace SmallCaliber::Platform
{
    // In real pixels, whatever scale is set in Windows.
    struct WindowSize
    {
        int width = 0;
        int height = 0;

        bool operator==(const WindowSize&) const = default;
    };

    // The sizes that can be chosen on a monitor, from the smallest to the largest.
    struct DisplayResolutions
    {
        // Sizes of the window that fit on the screen.
        std::vector<WindowSize> windowed;

        // Sizes of the picture that is stretched over the whole screen. All have the shape of the screen: another one would
        // make everything wider or narrower. The last one is the screen itself.
        std::vector<WindowSize> borderless;

        // Used until the player chooses something.
        WindowSize defaultWindowed;
        WindowSize screen;
    };

    // The modes are all sizes that the monitor supports, in any order and with repetitions. The usable size is the screen
    // without the taskbar.
    [[nodiscard]] DisplayResolutions CalculateDisplayResolutions(std::span<const WindowSize> modes, WindowSize screen,
                                                                 WindowSize usableSize);

    // The wanted size if it is one of the available ones, otherwise the default. The wanted size may come from another
    // monitor or be empty.
    [[nodiscard]] WindowSize ChooseResolution(std::span<const WindowSize> available, WindowSize wanted,
                                              WindowSize defaultSize);
}
