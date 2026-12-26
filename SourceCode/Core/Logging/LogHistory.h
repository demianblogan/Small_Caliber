#pragma once

#include "Core/Logging/Log.h"

#include <cstddef>
#include <cstdint>
#include <deque>
#include <mutex>
#include <string>
#include <utility>

namespace SmallCaliber::Core
{
    // One line of the log in parts, so that it can be filtered and colored.
    struct LogEntry
    {
        std::string time; // As in the file: "12:03:41.512"
        LogLevel level = LogLevel::Info;
        LogCategory category = LogCategory::Core;
        std::string message;
    };

    // The last lines of the log in memory. A new line pushes out the oldest one when there is no place left. The log writes
    // from any thread while the interface reads, so every access is locked.
    class LogHistory
    {
    public:
        static constexpr std::size_t DefaultMaxEntryCount = 2000;

        explicit LogHistory(std::size_t maxEntryCount = DefaultMaxEntryCount);

        // A message of several lines becomes several entries: a list with rows of equal height is much faster to draw.
        void Add(const LogEntry& entry);
        void Clear();

        // How many entries have ever been added. It changes when there is something new to show.
        [[nodiscard]] std::uint64_t GetAddedCount() const;

        // Calls the reader with all entries, the oldest first. The reader must not write to the log: the history is locked
        // meanwhile, and the thread would wait for itself.
        template <typename Reader>
        void Read(Reader&& reader) const
        {
            const std::scoped_lock lock(m_mutex);
            std::forward<Reader>(reader)(m_entries);
        }

    private:
        mutable std::mutex m_mutex; // Reading locks it, too
        std::deque<LogEntry> m_entries;
        std::size_t m_maxEntryCount = 0;
        std::uint64_t m_addedCount = 0;
    };
}
