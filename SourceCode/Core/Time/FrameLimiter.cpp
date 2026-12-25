#include "Core/Time/FrameLimiter.h"

#include <algorithm>

namespace SmallCaliber::Core
{
    Duration FrameLimiter::PlanFrame(TimePoint now, int maxFPS) noexcept
    {
        if (maxFPS <= 0)
        {
            m_nextFrameTime = now;
            return Duration::zero();
        }

        // After a frame that took too long the schedule starts anew. Catching up would show many frames at once.
        const TimePoint startTime = std::max(m_nextFrameTime, now);
        m_nextFrameTime = startTime + Duration(std::chrono::seconds(1)) / maxFPS;

        return startTime - now;
    }
}
