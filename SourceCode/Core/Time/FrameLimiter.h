#pragma once

#include "Core/Time/Clock.h"

namespace SmallCaliber::Core
{
    // Calculates when the next frame may start, so that there are not more frames in a second than wanted. The waiting is
    // done by the caller, and the time is given from outside, so tests can use any times.
    //
    // Frames start by a schedule and not "some time after the previous one": if a wait lasts a little too long, the next
    // one is shorter, and the frame rate stays exact.
    class FrameLimiter
    {
    public:
        // Called once before every frame. Returns how long to wait before it starts. A limit of 0 means no limit.
        [[nodiscard]] Duration PlanFrame(TimePoint now, int maxFPS) noexcept;

    private:
        TimePoint m_nextFrameTime;
    };
}
