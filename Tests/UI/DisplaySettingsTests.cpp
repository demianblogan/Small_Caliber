#include "UI/DisplaySettings.h"

#include <gtest/gtest.h>

namespace SmallCaliber::UI
{
    TEST(DisplaySettingsTests, FPSLimitIsUsedOnlyWithoutVSync)
    {
        EXPECT_EQ(GetUsedFPSLimit(DisplaySettings{.isVSyncOn = true, .FPSLimit = 30}), 0);
        EXPECT_EQ(GetUsedFPSLimit(DisplaySettings{.isVSyncOn = false, .FPSLimit = 30}), 30);
    }
}
