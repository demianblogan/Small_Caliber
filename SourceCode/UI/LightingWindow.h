#pragma once

#include "Renderer/LightingSettings.h"

namespace SmallCaliber::UI
{
    // A window of the developer console with the LightingSettings. A change is seen at once behind it.
    class LightingWindow
    {
    public:
        void Toggle() noexcept;
        [[nodiscard]] bool IsVisible() const noexcept;

        // Called between Platform::DebugInterface::StartFrame() and the drawing of the frame.
        void Draw(Renderer::LightingSettings& settings);

    private:
        bool m_isVisible = false;
    };
}
