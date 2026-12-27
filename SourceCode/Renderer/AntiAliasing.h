#pragma once

#include <array>
#include <string_view>

namespace SmallCaliber::Renderer
{
    // How the edges in the picture are smoothed.
    enum class AntiAliasing
    {
        Off,
        TAA,  // Puts the last pictures together, see TemporalAntiAliasing.hlsl
        FSR,  // The same with the library of AMD, see FSRUpscaler.h
        DLSS, // The same with the library of NVIDIA, see DLSSUpscaler.h
    };

    // In the order of the values.
    inline constexpr std::array<std::string_view, 4> AntiAliasingNames{"Off", "TAA", "FSR", "DLSS"};

    // What works on this computer. Off and TAA always do.
    struct AntiAliasingSupport
    {
        // True until it was chosen and could not be started.
        bool isFSRAvailable = true;

        // The same, but false from the start on a video card that is known not to have it.
        bool isDLSSAvailable = true;

        [[nodiscard]] constexpr bool IsAvailable(AntiAliasing kind) const noexcept
        {
            switch (kind)
            {
                case AntiAliasing::FSR:
                    return isFSRAvailable;
                case AntiAliasing::DLSS:
                    return isDLSSAvailable;
                default:
                    return true;
            }
        }
    };
}
