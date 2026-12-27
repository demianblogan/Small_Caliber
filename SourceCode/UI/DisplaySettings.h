#pragma once

#include "Platform/DisplayResolutions.h"
#include "Platform/ScreenMode.h"
#include "Renderer/AntiAliasing.h"
#include "Renderer/DLSSPreset.h"
#include "Renderer/FSRPreset.h"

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
        Platform::ScreenMode screenMode = Platform::ScreenMode::Borderless;

        // The size of the window. Empty until something is chosen; Platform::ChooseResolution() then takes the default.
        // Without a border the picture is always as large as the screen, and a preset of FSR or DLSS makes the game faster.
        Platform::WindowSize windowedResolution;

        Renderer::AntiAliasing antiAliasing = Renderer::AntiAliasing::TAA;

        // Each is used only with its own kind of anti-aliasing.
        Renderer::FSRPreset FSRQuality = Renderer::FSRPreset::Quality;
        Renderer::DLSSPreset DLSSQuality = Renderer::DLSSPreset::Quality;

        bool isVSyncOn = true;

        // The most frames in a second, 0 for no limit. Only without V-Sync, see GetUsedFPSLimit().
        int FPSLimit = 0;

        PerformanceDisplay performanceDisplay = PerformanceDisplay::Off;

        // The size of the developer console in percent. Multiplies the scale that is set in Windows.
        int consoleScale = 100;

        bool operator==(const DisplaySettings&) const = default;
    };

    // With V-Sync the monitor sets the pace, and a limit on top of it would only make the movement uneven. So the limit is
    // kept, but not used: 0.
    [[nodiscard]] int GetUsedFPSLimit(const DisplaySettings& settings) noexcept;
}
