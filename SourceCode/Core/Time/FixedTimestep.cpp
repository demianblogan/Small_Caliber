#include "Core/Time/FixedTimestep.h"

#include <cassert>

namespace SmallCaliber::Core
{
    FixedTimestep::FixedTimestep(int ticksPerSecond) noexcept
    {
        assert(ticksPerSecond > 0);
        m_tickDuration = Duration(std::chrono::seconds(1)) / ticksPerSecond;
    }

    int FixedTimestep::Advance(Duration frameTime) noexcept
    {
        assert(frameTime >= Duration::zero());

        m_waitingTime += frameTime;
        const auto tickCount = m_waitingTime / m_tickDuration;
        m_waitingTime %= m_tickDuration;

        return static_cast<int>(tickCount);
    }

    Duration FixedTimestep::GetTickDuration() const noexcept
    {
        return m_tickDuration;
    }

    float FixedTimestep::GetInterpolationFactor() const noexcept
    {
        return ConvertToSeconds(m_waitingTime) / ConvertToSeconds(m_tickDuration);
    }
}
