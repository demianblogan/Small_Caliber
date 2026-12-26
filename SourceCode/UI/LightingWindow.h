#pragma once

#include "Renderer/LightingSettings.h"
#include "Renderer/SceneLight.h"

namespace SmallCaliber::UI
{
    // A window of the developer console with the LightingSettings, which are saved, and with the light of the level, which is
    // not: it belongs to the level and is changed here only for a try. A change is seen at once behind it.
    class LightingWindow
    {
    public:
        void Toggle() noexcept;
        [[nodiscard]] bool IsVisible() const noexcept;

        // Called between Platform::DebugInterface::StartFrame() and the drawing of the frame.
        void Draw(Renderer::LightingSettings& settings, Renderer::SceneLight& light, const Renderer::SceneLight& levelLight);

    private:
        bool m_isVisible = false;
    };
}
