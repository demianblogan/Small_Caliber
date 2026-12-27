#include "Renderer/FSRPreset.h"

#include <algorithm>
#include <cmath>
#include <cstddef>

namespace SmallCaliber::Renderer
{
    namespace
    {
        // How many times larger the picture is at each side, in the order of the presets. The numbers are AMD's.
        constexpr std::array<float, FSRPresetNames.size()> Ratios{1.0f, 1.5f, 1.7f, 2.0f, 3.0f};

        float GetRatio(FSRPreset preset) noexcept
        {
            return Ratios[static_cast<std::size_t>(preset)];
        }
    }

    int CalculateScenePercent(FSRPreset preset) noexcept
    {
        return static_cast<int>(std::lround(100.0f / GetRatio(preset)));
    }

    Platform::WindowSize CalculateSceneSize(FSRPreset preset, Platform::WindowSize pictureSize) noexcept
    {
        const float ratio = GetRatio(preset);

        return Platform::WindowSize{.width = std::max(static_cast<int>(static_cast<float>(pictureSize.width) / ratio), 1),
                                    .height = std::max(static_cast<int>(static_cast<float>(pictureSize.height) / ratio), 1)};
    }
}
