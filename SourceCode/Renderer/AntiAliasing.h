#pragma once

#include <array>
#include <string_view>

namespace SmallCaliber::Renderer
{
    // How the edges in the picture are smoothed.
    enum class AntiAliasing
    {
        Off,
        TAA, // Puts the last pictures together, see TemporalAntiAliasing.hlsl
        FSR, // The same with the library of AMD, see FSRUpscaler.h
    };

    // In the order of the values.
    inline constexpr std::array<std::string_view, 3> AntiAliasingNames{"Off", "TAA", "FSR"};
}
