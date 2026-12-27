#pragma once

#include "Renderer/PostEffectSettings.h"

namespace SmallCaliber::UI
{
    // A window of the developer console with the PostEffectSettings. A change is seen at once behind it.
    class PostEffectsWindow
    {
    public:
        void Toggle() noexcept;
        [[nodiscard]] bool IsVisible() const noexcept;

        // Called between Platform::DebugInterface::StartFrame() and the drawing of the frame.
        void Draw(Renderer::PostEffectSettings& settings, Renderer::AntiAliasing antiAliasing);

    private:
        bool m_isVisible = false;
    };
}
