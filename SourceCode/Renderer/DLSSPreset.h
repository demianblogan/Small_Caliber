#pragma once

#include <array>
#include <cstddef>
#include <string_view>

namespace SmallCaliber::Renderer
{
    // How large the scene is that DLSS stretches over the picture. A smaller one is faster and shows fewer details.
    enum class DLSSPreset
    {
        DLAA, // The full size: DLSS only smooths
        Quality,
        Balanced,
        Performance,
        UltraPerformance,
    };

    // In the order of the values.
    inline constexpr std::array<std::string_view, 5> DLSSPresetNames{"DLAA", "Quality", "Balanced", "Performance",
                                                                     "Ultra Performance"};

    // About how wide the scene is in percent of the width of the picture. The height has the same relation. The exact size is
    // decided by DLSS, see DLSSUpscaler::SetPreset().
    [[nodiscard]] constexpr int GetScenePercent(DLSSPreset preset) noexcept
    {
        constexpr std::array<int, DLSSPresetNames.size()> Percents{100, 67, 58, 50, 33};

        return Percents[static_cast<std::size_t>(preset)];
    }

    // The neural network inside of DLSS.
    enum class DLSSModel
    {
        Convolutional, // The older kind: faster
        Transformer,   // The newer kind: finer details, but slow on the first generations of GeForce RTX
    };

    // In the order of the values.
    inline constexpr std::array<std::string_view, 2> DLSSModelNames{"convolutional", "transformer"};
}
