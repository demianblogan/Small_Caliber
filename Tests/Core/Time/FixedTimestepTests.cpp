#include "Core/Time/FixedTimestep.h"

#include <gtest/gtest.h>

namespace SmallCaliber::Core
{
    using namespace std::chrono_literals;

    // 10 ticks per second: a tick is 100 ms.
    class FixedTimestepTest : public ::testing::Test
    {
    protected:
        FixedTimestep m_timestep{10};
    };

    TEST_F(FixedTimestepTest, CalculatesTickDuration)
    {
        EXPECT_EQ(m_timestep.GetTickDuration(), 100ms);
    }

    TEST_F(FixedTimestepTest, CollectsShortFramesIntoTick)
    {
        EXPECT_EQ(m_timestep.Advance(40ms), 0);
        EXPECT_EQ(m_timestep.Advance(40ms), 0);
        EXPECT_EQ(m_timestep.Advance(40ms), 1);
    }

    TEST_F(FixedTimestepTest, SplitsLongFrameIntoTicks)
    {
        EXPECT_EQ(m_timestep.Advance(350ms), 3);
        EXPECT_EQ(m_timestep.Advance(50ms), 1);
    }

    TEST_F(FixedTimestepTest, InterpolationFactorIsPassedPartOfTick)
    {
        EXPECT_FLOAT_EQ(m_timestep.GetInterpolationFactor(), 0.0f);

        EXPECT_EQ(m_timestep.Advance(125ms), 1);
        EXPECT_FLOAT_EQ(m_timestep.GetInterpolationFactor(), 0.25f);
    }

    TEST_F(FixedTimestepTest, InterpolationFactorIsNeverAboveOne)
    {
        EXPECT_EQ(m_timestep.Advance(100ms - 1ns), 0);
        EXPECT_LE(m_timestep.GetInterpolationFactor(), 1.0f);
    }

    TEST(FixedTimestep, SimulatesSameTimeAtAnyFrameRate)
    {
        for (const int FPS : {15, 30, 60, 75, 144, 1000})
        {
            FixedTimestep timestep(60);
            const Duration frameTime = Duration(1s) / FPS;

            int tickCount = 0;
            for (int frame = 0; frame < FPS * 10; ++frame)
                tickCount += timestep.Advance(frameTime);

            // 10 s are 600 ticks. The last one may still wait for some nanoseconds that rounding took.
            EXPECT_NEAR(tickCount, 600, 1) << "at " << FPS << " FPS";
        }
    }
}
