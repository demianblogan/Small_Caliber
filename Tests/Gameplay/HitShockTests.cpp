#include "Gameplay/HitShock.h"

#include <gtest/gtest.h>

namespace SmallCaliber::Gameplay
{
    TEST(HitShockTests, IsStrongestAtOnceAndFadesAway)
    {
        constexpr float Tick = 1.0f / 60.0f;

        HitShock shock;
        EXPECT_FLOAT_EQ(shock.GetStrength(1.0f), 0.0f);

        shock.Update(Tick);
        shock.Add(10.0f);
        EXPECT_FLOAT_EQ(shock.GetStrength(0.0f), 0.0f);
        const float first = shock.GetStrength(1.0f);
        EXPECT_GT(first, 0.5f);

        shock.Update(Tick);
        EXPECT_FLOAT_EQ(shock.GetStrength(0.0f), first);
        EXPECT_LT(shock.GetStrength(1.0f), first);

        for (float time = 0.0f; time < 1.5f; time += Tick)
            shock.Update(Tick);
        EXPECT_EQ(shock.GetStrength(1.0f), 0.0f);
    }

    TEST(HitShockTests, SeveralHitsAddUpToOne)
    {
        HitShock shock;
        shock.Add(10.0f);
        const float one = shock.GetStrength(1.0f);
        shock.Add(10.0f);
        EXPECT_GT(shock.GetStrength(1.0f), one);
        shock.Add(25.0f);
        EXPECT_FLOAT_EQ(shock.GetStrength(1.0f), 1.0f);

        shock.Clear();
        EXPECT_EQ(shock.GetStrength(0.0f), 0.0f);
        EXPECT_EQ(shock.GetStrength(1.0f), 0.0f);
    }
}
