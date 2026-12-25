#include "Core/Time/FrameTimer.h"

#include <gtest/gtest.h>

namespace SmallCaliber::Core
{
    using namespace std::chrono_literals;

    TEST(FrameTimer, MeasuresTimeSincePreviousFrame)
    {
        const TimePoint start{};
        FrameTimer timer(start);

        EXPECT_EQ(timer.StartFrame(start + 16ms), 16ms);
        EXPECT_EQ(timer.StartFrame(start + 50ms), 34ms);
    }

    TEST(FrameTimer, LimitsLongFrame)
    {
        const TimePoint start{};
        FrameTimer timer(start);

        EXPECT_EQ(timer.StartFrame(start + 5s), FrameTimer::MaxFrameTime);
        // The lost time is not caught up later.
        EXPECT_EQ(timer.StartFrame(start + 5s + 10ms), 10ms);
    }
}
