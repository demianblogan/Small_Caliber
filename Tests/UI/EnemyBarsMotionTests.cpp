#include "UI/EnemyBarsMotion.h"

#include <gtest/gtest.h>

#include <array>

namespace SmallCaliber::UI
{
    using HurtEnemy = Gameplay::GameSession::HurtEnemy;

    TEST(EnemyBarsMotionTests, EveryHitIsRemembered)
    {
        EnemyBarsMotion motion;
        motion.Update({}, 1.0);
        EXPECT_TRUE(motion.GetBars().empty());

        motion.Update(std::array{HurtEnemy{.id = 7, .health = 20.0f, .fullHealth = 30.0f}}, 2.0);
        motion.Update(std::array{HurtEnemy{.id = 7, .health = 20.0f, .fullHealth = 30.0f}}, 2.5);
        motion.Update(std::array{HurtEnemy{.id = 7, .health = 10.0f, .fullHealth = 30.0f}}, 3.0);
        ASSERT_EQ(motion.GetBars().size(), 1);

        const EnemyBarsMotion::Bar& bar = motion.GetBars().front();
        EXPECT_FLOAT_EQ(bar.health, 10.0f);
        ASSERT_EQ(bar.losses.size(), 2);
        EXPECT_FLOAT_EQ(bar.losses.front().to, 30.0f);
        EXPECT_EQ(bar.losses.front().time, 2.0);
        EXPECT_FLOAT_EQ(bar.losses.back().from, 10.0f);
        EXPECT_FLOAT_EQ(bar.losses.back().to, 20.0f);
        EXPECT_FALSE(bar.endTime.has_value());
    }

    TEST(EnemyBarsMotionTests, BarStaysForAMomentAfterTheEnd)
    {
        EnemyBarsMotion motion;
        motion.Update(std::array{HurtEnemy{.id = 7, .health = 10.0f, .fullHealth = 20.0f},
                                 HurtEnemy{.id = 8, .health = 10.0f, .fullHealth = 20.0f}},
                      1.0);
        motion.Update(std::array{HurtEnemy{.id = 8, .health = 10.0f, .fullHealth = 20.0f}}, 2.0);
        ASSERT_EQ(motion.GetBars().size(), 2);
        EXPECT_FLOAT_EQ(motion.GetBars().front().health, 0.0f);
        EXPECT_EQ(motion.GetBars().front().endTime, 2.0);

        motion.Update(std::array{HurtEnemy{.id = 8, .health = 10.0f, .fullHealth = 20.0f}}, 3.0);
        ASSERT_EQ(motion.GetBars().size(), 1);
        EXPECT_EQ(motion.GetBars().front().id, 8);
    }

    TEST(EnemyBarsMotionTests, NewStartRemovesAllBars)
    {
        EnemyBarsMotion motion;
        motion.Update(std::array{HurtEnemy{.id = 7, .health = 10.0f, .fullHealth = 20.0f}}, 5.0);
        motion.Update({}, 0.0);
        EXPECT_TRUE(motion.GetBars().empty());
    }
}
