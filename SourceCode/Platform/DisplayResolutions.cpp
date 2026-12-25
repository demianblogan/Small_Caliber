#include "Platform/DisplayResolutions.h"

#include <algorithm>
#include <cmath>
#include <utility>

namespace SmallCaliber::Platform
{
    namespace
    {
        // Monitors also list sizes from the last century, which nobody plays in.
        constexpr int MinWidth = 1024;

        // A window needs room for its title bar too.
        constexpr double MaxWindowedFraction = 0.95;

        // By default there is much room left around the window.
        constexpr double DefaultWindowedFraction = 0.75;

        bool FitsInto(WindowSize size, WindowSize area, double fraction)
        {
            return size.width <= area.width * fraction && size.height <= area.height * fraction;
        }

        bool HaveSameShape(WindowSize first, WindowSize second)
        {
            // 1366 x 768 is meant to be 16:9 but is not exactly.
            constexpr double Tolerance = 0.01;
            const double firstRatio = static_cast<double>(first.width) / first.height;
            const double secondRatio = static_cast<double>(second.width) / second.height;

            return std::abs(firstRatio - secondRatio) < Tolerance;
        }
    }

    DisplayResolutions CalculateDisplayResolutions(std::span<const WindowSize> modes, WindowSize screen, WindowSize usableSize)
    {
        // A monitor lists a size once for every refresh rate.
        std::vector<WindowSize> sizes(modes.begin(), modes.end());
        std::ranges::sort(sizes, {}, [](WindowSize size) { return std::pair(size.width, size.height); });
        const auto repetitions = std::ranges::unique(sizes);
        sizes.erase(repetitions.begin(), repetitions.end());

        DisplayResolutions resolutions{
            // If no size of the monitor is small enough.
            .defaultWindowed = {.width = static_cast<int>(usableSize.width * DefaultWindowedFraction),
                                .height = static_cast<int>(usableSize.height * DefaultWindowedFraction)},
            .screen = screen,
        };

        for (const WindowSize size : sizes)
        {
            if (size.width < MinWidth || size.height <= 0)
                continue;

            if (FitsInto(size, usableSize, MaxWindowedFraction))
                resolutions.windowed.push_back(size);

            const bool isSmaller = size != screen && FitsInto(size, screen, 1.0);
            if (isSmaller && HaveSameShape(size, screen))
                resolutions.borderless.push_back(size);

            // The largest one with the shape of the screen wins, because the sizes grow.
            if (FitsInto(size, usableSize, DefaultWindowedFraction) && HaveSameShape(size, screen))
                resolutions.defaultWindowed = size;
        }

        resolutions.borderless.push_back(screen);

        return resolutions;
    }

    WindowSize ChooseResolution(std::span<const WindowSize> available, WindowSize wanted, WindowSize defaultSize)
    {
        return std::ranges::contains(available, wanted) ? wanted : defaultSize;
    }
}
