#pragma once

#include "UI/GameplaySettings.h"

namespace SmallCaliber::UI
{
    // A window of the developer console with the GameplaySettings. A change is seen at once behind it. Later the menu of the
    // game shows the same settings.
    class GameplayWindow
    {
    public:
        void Toggle() noexcept;
        [[nodiscard]] bool IsVisible() const noexcept;

        // Called between Platform::DebugInterface::StartFrame() and the drawing of the frame.
        void Draw(GameplaySettings& settings);

    private:
        bool m_isVisible = false;
    };
}
