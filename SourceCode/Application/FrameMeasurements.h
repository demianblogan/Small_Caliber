#pragma once

#include "Core/Time/Clock.h"
#include "Renderer/PassTime.h"

#include <span>
#include <vector>

namespace SmallCaliber
{
    // How long one frame took.
    struct FrameMeasurement
    {
        Core::Duration frame{};     // From the start of the frame to the start of the next one
        Core::Duration processor{}; // Only the work, without waiting
        Core::Duration videoCard{};
    };

    // What many frames together say about the speed of the game.
    struct MeasurementSummary
    {
        float FPS = 0.0f;

        // The FPS of the slowest hundredth of the frames alone. A game that stutters has a good average and a bad number here.
        float slowestFPS = 0.0f;

        Core::Duration longestFrame{};

        // Averages.
        Core::Duration processor{};
        Core::Duration videoCard{};
        std::vector<Renderer::PassTime> passes;
    };

    class FrameMeasurements
    {
    public:
        void Add(const FrameMeasurement& measurement, std::span<const Renderer::PassTime> passes);

        // Without frames everything is 0.
        [[nodiscard]] MeasurementSummary Summarize() const;

    private:
        std::vector<FrameMeasurement> m_measurements;
        std::vector<Renderer::PassTime> m_passSums;
    };
}
