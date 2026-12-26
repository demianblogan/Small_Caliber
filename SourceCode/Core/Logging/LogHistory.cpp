#include "Core/Logging/LogHistory.h"

#include <ranges>
#include <string_view>

namespace SmallCaliber::Core
{
    LogHistory::LogHistory(std::size_t maxEntryCount)
        : m_maxEntryCount(maxEntryCount)
    {}

    void LogHistory::Add(const LogEntry& entry)
    {
        const std::scoped_lock lock(m_mutex);
        for (const auto line : std::views::split(std::string_view(entry.message), '\n'))
        {
            m_entries.push_back(LogEntry{
                .time = entry.time,
                .level = entry.level,
                .category = entry.category,
                .message = std::string(std::string_view(line)),
            });
            ++m_addedCount;

            if (m_entries.size() > m_maxEntryCount)
                m_entries.pop_front();
        }
    }

    void LogHistory::Clear()
    {
        const std::scoped_lock lock(m_mutex);
        m_entries.clear();
    }

    std::uint64_t LogHistory::GetAddedCount() const
    {
        const std::scoped_lock lock(m_mutex);

        return m_addedCount;
    }
}
