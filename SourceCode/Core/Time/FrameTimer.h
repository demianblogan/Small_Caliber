#pragma once

#include "Core/Time/Clock.h"

namespace SmallCaliber::Core
{
    // Measures how long every frame takes. The current time is given from outside, so tests can use any times.
    class FrameTimer
    {
    public:
        // A longer frame counts as this long. After a breakpoint or a long hitch the game goes on from where it was and
        // does not try to catch up. Below 10 FPS the game therefore slows down: without a limit, a computer too slow to
        // simulate in real time would get more work with every frame, until the game freezes.
        static constexpr Duration MaxFrameTime = std::chrono::milliseconds(100);

        explicit FrameTimer(TimePoint startTime) noexcept;

        // Called once at the start of every frame. Returns the time since the previous call, at most MaxFrameTime.
        [[nodiscard]] Duration StartFrame(TimePoint now) noexcept;

    private:
        TimePoint m_previousTime;
    };
}
