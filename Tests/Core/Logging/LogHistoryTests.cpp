#include "Core/Logging/LogHistory.h"

#include <gtest/gtest.h>

#include <vector>

namespace SmallCaliber::Core
{
    namespace
    {
        std::vector<std::string> GetMessages(const LogHistory& history)
        {
            std::vector<std::string> messages;
            history.Read(
                [&messages](const std::deque<LogEntry>& entries)
                {
                    for (const LogEntry& entry : entries)
                        messages.push_back(entry.message);
                });

            return messages;
        }
    }

    TEST(LogHistoryTests, NewEntriesPushOutTheOldest)
    {
        LogHistory history(2);
        for (const char* message : {"One", "Two", "Three"})
            history.Add(LogEntry{.message = message});

        EXPECT_EQ(GetMessages(history), (std::vector<std::string>{"Two", "Three"}));
        EXPECT_EQ(history.GetAddedCount(), 3);
    }

    TEST(LogHistoryTests, EveryLineIsAnEntry)
    {
        LogHistory history;
        history.Add(LogEntry{.time = "12:00:00.000", .level = LogLevel::Error, .message = "First\nSecond"});

        EXPECT_EQ(GetMessages(history), (std::vector<std::string>{"First", "Second"}));
        history.Read(
            [](const std::deque<LogEntry>& entries)
            {
                EXPECT_EQ(entries.back().time, "12:00:00.000");
                EXPECT_EQ(entries.back().level, LogLevel::Error);
            });
    }

    TEST(LogHistoryTests, ClearRemovesEverythingButTheCount)
    {
        LogHistory history;
        history.Add(LogEntry{.message = "Old"});
        history.Clear();

        EXPECT_TRUE(GetMessages(history).empty());
        EXPECT_EQ(history.GetAddedCount(), 1);
    }
}
