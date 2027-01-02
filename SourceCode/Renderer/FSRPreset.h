#pragma once

#include "Platform/DisplayResolutions.h"

#include <array>
#include <string_view>

namespace SmallCaliber::Renderer
{
    // How large the scene is that FSR stretches over the picture. A smaller one is faster and shows fewer details.
    enum class FSRPreset
    {
        NativeAA,
        Quality,
        Balanced,
        Performance,
        UltraPerformance,
    };

    // In the order of the values.
    inline constexpr std::array<std::string_view, 5> FSRPresetNames{"Native AA", "Quality", "Balanced", "Performance",
                                                                    "Ultra performance"};

    // The width of the scene in percent of the width of the picture. The height has the same relation.
    [[nodiscard]] int CalculateScenePercent(FSRPreset preset) noexcept;

    // At least one pixel.
    [[nodiscard]] Platform::WindowSize CalculateSceneSize(FSRPreset preset, Platform::WindowSize pictureSize) noexcept;
}
