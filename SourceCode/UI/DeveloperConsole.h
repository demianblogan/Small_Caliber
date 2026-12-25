#pragma once

#include "Platform/DisplayResolutions.h"
#include "UI/DisplaySettings.h"

namespace SmallCaliber::UI
{
    // A bar with menus at the top of the picture, for the developer. Hidden at first. It is there in Release too, because
    // only there the speed of the game can be judged.
    class DeveloperConsole
    {
    public:
        void Toggle() noexcept;

        // Changes the settings when something is chosen. Called between Platform::DebugInterface::StartFrame() and the
        // drawing of the frame.
        void Draw(DisplaySettings& settings, const Platform::DisplayResolutions& resolutions) const;

    private:
        bool m_isVisible = false;
    };
}
