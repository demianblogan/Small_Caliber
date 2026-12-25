#include "Input/PressDetector.h"

#include <gtest/gtest.h>

namespace SmallCaliber::Input
{
    TEST(PressDetectorTests, LongPressCountsOnce)
    {
        PressDetector detector;

        EXPECT_FALSE(detector.Update(false));
        EXPECT_TRUE(detector.Update(true));
        EXPECT_FALSE(detector.Update(true));
        EXPECT_FALSE(detector.Update(true));
    }

    TEST(PressDetectorTests, NextPressCountsAfterRelease)
    {
        PressDetector detector;

        EXPECT_TRUE(detector.Update(true));
        EXPECT_FALSE(detector.Update(false));
        EXPECT_TRUE(detector.Update(true));
    }
}
