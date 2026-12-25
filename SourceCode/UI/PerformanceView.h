#pragma once

#include "Core/Time/Clock.h"
#include "Core/Time/DurationHistory.h"
#include "Platform/DisplayResolutions.h"
#include "Renderer/RenderSystem.h"
#include "UI/DisplaySettings.h"

namespace SmallCaliber::UI
{
    // The speed of the game in the top right corner. The mouse goes through it.
    class PerformanceView
    {
    public:
        // Called in every frame, also while nothing is shown: then the graph is full when it appears. The frame time is the
        // one from frame to frame, the processor time only the work in it.
        void AddMeasurements(Core::Duration frameTime, Core::Duration processorTime, Core::Duration videoCardTime) noexcept;

        // Called between Platform::DebugInterface::StartFrame() and the drawing of the frame.
        void Draw(PerformanceDisplay display, Platform::WindowSize pictureSize,
                  const Renderer::FrameStatistics& statistics) const;

    private:
        void DrawDetails(Platform::WindowSize pictureSize, const Renderer::FrameStatistics& statistics) const;
        void DrawGraph() const;

        struct FrameTimes
        {
            Core::Duration frame{};
            Core::Duration processor{};
            Core::Duration videoCard{};
        };

        Core::DurationHistory m_history; // For the graph

        // Numbers that change in every frame cannot be read, so averages are shown and calculated twice a second.
        FrameTimes m_averages;
        FrameTimes m_sums;
        int m_sumCount = 0;
    };
}
