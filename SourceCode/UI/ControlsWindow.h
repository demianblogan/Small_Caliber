#pragma once

#include "UI/ControlSettings.h"

namespace SmallCaliber::UI
{
    // A window of the developer console with the ControlSettings and a live picture of the sticks: it shows at once whether a
    // stick comes back to the middle and how large its dead zone has to be.
    class ControlsWindow
    {
    public:
        void Toggle() noexcept;
        [[nodiscard]] bool IsVisible() const noexcept;

        // Called between Platform::DebugInterface::StartFrame() and the drawing of the frame.
        void Draw(ControlSettings& settings, const Input::Gamepad& gamepad);

    private:
        bool m_isVisible = false;
    };
}
