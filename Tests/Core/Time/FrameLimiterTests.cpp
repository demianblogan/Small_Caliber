#include "Core/Time/FrameLimiter.h"

#include <gtest/gtest.h>

namespace SmallCaliber::Core
{
    using namespace std::chrono_literals;

    namespace
    {
        constexpr TimePoint Start{1h};
    }

    TEST(FrameLimiterTests, WithoutLimitNothingWaits)
    {
        FrameLimiter limiter;

        EXPECT_EQ(limiter.PlanFrame(Start, 0), 0ms);
        EXPECT_EQ(limiter.PlanFrame(Start + 1ms, 0), 0ms);
    }

    TEST(FrameLimiterTests, FastFrameWaitsForItsTurn)
    {
        FrameLimiter limiter;

        EXPECT_EQ(limiter.PlanFrame(Start, 100), 0ms);
        EXPECT_EQ(limiter.PlanFrame(Start + 3ms, 100), 7ms);
    }

    TEST(FrameLimiterTests, TooLongWaitMakesTheNextOneShorter)
    {
        FrameLimiter limiter;
        EXPECT_EQ(limiter.PlanFrame(Start, 100), 0ms);
        EXPECT_EQ(limiter.PlanFrame(Start + 3ms, 100), 7ms);

        // The frame should have started at 10 ms but started at 12 ms and took 3 ms. The next one still starts at 20 ms.
        EXPECT_EQ(limiter.PlanFrame(Start + 15ms, 100), 5ms);
    }

    TEST(FrameLimiterTests, SlowFrameIsNotCaughtUp)
    {
        FrameLimiter limiter;
        EXPECT_EQ(limiter.PlanFrame(Start, 100), 0ms);

        EXPECT_EQ(limiter.PlanFrame(Start + 35ms, 100), 0ms);
        EXPECT_EQ(limiter.PlanFrame(Start + 36ms, 100), 9ms);
    }

    TEST(FrameLimiterTests, LimitCanChangeAtAnyTime)
    {
        FrameLimiter limiter;
        EXPECT_EQ(limiter.PlanFrame(Start, 0), 0ms);

        EXPECT_EQ(limiter.PlanFrame(Start + 1ms, 100), 0ms);
        EXPECT_EQ(limiter.PlanFrame(Start + 2ms, 100), 9ms);
        EXPECT_EQ(limiter.PlanFrame(Start + 11ms, 0), 0ms);
    }
}
