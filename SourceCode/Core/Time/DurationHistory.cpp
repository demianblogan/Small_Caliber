#include "Core/Time/DurationHistory.h"

#include <algorithm>
#include <cassert>

namespace SmallCaliber::Core
{
    void DurationHistory::Add(Duration duration) noexcept
    {
        m_durations[m_nextIndex] = duration;
        m_nextIndex = (m_nextIndex + 1) % Capacity;
        m_count = std::min(m_count + 1, Capacity);
    }

    std::size_t DurationHistory::GetCount() const noexcept
    {
        return m_count;
    }

    Duration DurationHistory::Get(std::size_t index) const
    {
        assert(index < m_count);

        const std::size_t oldestIndex = m_count < Capacity ? 0 : m_nextIndex;

        return m_durations[(oldestIndex + index) % Capacity];
    }

    Duration DurationHistory::GetAverage() const
    {
        if (m_count == 0)
            return Duration::zero();

        Duration sum = Duration::zero();
        for (std::size_t index = 0; index < m_count; ++index)
            sum += Get(index);

        return sum / static_cast<Duration::rep>(m_count);
    }

    Duration DurationHistory::GetLongest() const
    {
        Duration longest = Duration::zero();
        for (std::size_t index = 0; index < m_count; ++index)
            longest = std::max(longest, Get(index));

        return longest;
    }
}
