#include "Gameplay/HitSigns.h"

#include <gtest/gtest.h>

namespace SmallCaliber::Gameplay
{
    TEST(HitSignsTests, OldSignsAreForgotten)
    {
        HitSigns signs;
        signs.Add(HitSign{.lostHealth = 10.0f, .time = 1.0});
        signs.Add(HitSign{.lostHealth = 20.0f, .time = 2.0});
        EXPECT_EQ(signs.GetAll().size(), 2);
        EXPECT_FLOAT_EQ(signs.GetAll().back().lostHealth, 20.0f);

        signs.Add(HitSign{.lostHealth = 30.0f, .time = 9.0});
        EXPECT_EQ(signs.GetAll().size(), 1);

        signs.Clear();
        EXPECT_TRUE(signs.GetAll().empty());
    }
}
