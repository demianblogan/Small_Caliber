#pragma once

#include "Gameplay/TankBalance.h"

#include <string>

namespace SmallCaliber::UI
{
    // A window of the developer console with sliders for the tank of the player and for every kind of enemy. Everything else
    // that moves and fights belongs here, too, once there is more than tanks. A change works at once, so it can be felt while
    // driving. Save keeps it, Reset goes back to what was saved last.
    class UnitsWindow
    {
    public:
        void Toggle() noexcept;
        [[nodiscard]] bool IsVisible() const noexcept;

        // Called between Platform::DebugInterface::StartFrame() and the drawing of the frame.
        void Draw(Gameplay::TankBalance& balance, Gameplay::TankBalanceFile& file);

    private:
        bool m_isVisible = false;
        std::string m_saveError; // Empty if the last saving went well
    };
}
