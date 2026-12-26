#include "UI/ControlSettings.h"

#include <gtest/gtest.h>

namespace SmallCaliber::UI
{
    TEST(ControlSettingsTests, DeadZonesAreAPartOfTheWay)
    {
        const Input::DeadZones deadZones = GetDeadZones(ControlSettings{.leftDeadZone = 5, .rightDeadZone = 60});

        EXPECT_FLOAT_EQ(deadZones.left, 0.05f);
        EXPECT_FLOAT_EQ(deadZones.right, 0.6f);
    }
}
