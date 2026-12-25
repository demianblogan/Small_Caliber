#pragma once

#include "Core/Time/Clock.h"
#include "Core/Time/DurationHistory.h"
#include "Input/TankControls.h"
#include "Platform/Window.h"
#include "Renderer/RenderSystem.h"

namespace SmallCaliber::UI
{
    // What the overlay shows.
    struct DebugInformation
    {
        Platform::WindowSize windowSize;
        Input::TankControls tankControls;
        Renderer::FrameStatistics renderer;
    };

    // A window over the game with facts for the developer. Hidden at first. It is there in Release too, because only there
    // the speed of the game can be judged.
    class DebugOverlay
    {
    public:
        void Toggle() noexcept;

        // Called in every frame, also while the overlay is hidden: then the graph is full when it is opened. The frame time
        // is the one from frame to frame, the processor time only the work in it.
        void AddMeasurements(Core::Duration frameTime, Core::Duration processorTime, Core::Duration videoCardTime) noexcept;

        // Called in every frame between Platform::DebugInterface::StartFrame() and the drawing of the frame.
        void Draw(const DebugInformation& information) const;

    private:
        void DrawPerformance(const Renderer::FrameStatistics& statistics) const;

        bool m_isVisible = false;
        Core::DurationHistory m_frameTimes;
        Core::DurationHistory m_processorTimes;
        Core::DurationHistory m_videoCardTimes;
    };
}
