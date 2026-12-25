#include "Core/Time/FrameTimer.h"

#include <algorithm>

namespace SmallCaliber::Core
{
    FrameTimer::FrameTimer(TimePoint startTime) noexcept
        : m_previousTime(startTime)
    {}

    Duration FrameTimer::StartFrame(TimePoint now) noexcept
    {
        const Duration frameTime = now - m_previousTime;
        m_previousTime = now;

        return std::min(frameTime, MaxFrameTime);
    }
}
