#include "Core/Time/DurationHistory.h"

#include <gtest/gtest.h>

#include <cstddef>

namespace SmallCaliber::Core
{
    using namespace std::chrono_literals;

    TEST(DurationHistoryTests, EmptyHistoryGivesZero)
    {
        const DurationHistory history;

        EXPECT_EQ(history.GetCount(), 0);
        EXPECT_EQ(history.GetAverage(), 0ms);
        EXPECT_EQ(history.GetLongest(), 0ms);
    }

    TEST(DurationHistoryTests, AverageAndLongestCountOnlyWhatWasAdded)
    {
        DurationHistory history;
        history.Add(10ms);
        history.Add(40ms);
        history.Add(16ms);

        EXPECT_EQ(history.GetCount(), 3);
        EXPECT_EQ(history.GetAverage(), 22ms);
        EXPECT_EQ(history.GetLongest(), 40ms);
    }

    TEST(DurationHistoryTests, FullHistoryForgetsTheOldest)
    {
        DurationHistory history;
        history.Add(1s);
        for (std::size_t index = 0; index < DurationHistory::Capacity; ++index)
            history.Add(std::chrono::milliseconds(index));

        EXPECT_EQ(history.GetCount(), DurationHistory::Capacity);
        EXPECT_EQ(history.Get(0), 0ms);
        EXPECT_EQ(history.Get(DurationHistory::Capacity - 1), std::chrono::milliseconds(DurationHistory::Capacity - 1));
        EXPECT_EQ(history.GetLongest(), std::chrono::milliseconds(DurationHistory::Capacity - 1));
    }
}
