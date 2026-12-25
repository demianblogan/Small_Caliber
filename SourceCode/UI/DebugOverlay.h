#pragma once

#include "Input/TankControls.h"
#include "Platform/Window.h"

namespace SmallCaliber::UI
{
    // What the overlay shows.
    struct DebugInformation
    {
        Platform::WindowSize windowSize;
        Input::TankControls tankControls;
    };

    // A window over the game with facts for the developer. Hidden at first. It is there in Release too, because only there
    // the speed of the game can be judged.
    class DebugOverlay
    {
    public:
        void Toggle() noexcept;

        // Called in every frame between Platform::DebugInterface::StartFrame() and the drawing of the frame.
        void Draw(const DebugInformation& information) const;

    private:
        bool m_isVisible = false;
    };
}
