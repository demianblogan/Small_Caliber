#pragma once

#include "Core/Time/Clock.h"
#include "Core/Time/FixedTimestep.h"

#include <cstdint>

namespace SmallCaliber
{
    // Owns everything in the game and runs the main loop.
    class Application
    {
    public:
        // Returns when the game is closed.
        void Run();

    private:
        static constexpr int TicksPerSecond = 60;

        void ProcessEvents();

        // One step of the simulation. All steps have the same length.
        void FixedUpdate();

        void Render();

        Core::FixedTimestep m_fixedTimestep{TicksPerSecond};
        bool m_isRunning = true;

        std::uint64_t m_tickCount = 0;
        std::uint64_t m_frameCount = 0;

        // TODO(Application): the window closes the game instead of a timer.
        Core::TimePoint m_closeTime = Core::Clock::now() + std::chrono::seconds(3);
    };
}
