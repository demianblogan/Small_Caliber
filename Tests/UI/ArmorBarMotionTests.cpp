#include "UI/ArmorBarMotion.h"

#include <gtest/gtest.h>

#include <array>
#include <cstddef>

namespace SmallCaliber::UI
{
    namespace
    {
        constexpr double Frame = 1.0 / 60.0;

        void Wait(ArmorBarMotion& motion, float armor, double& time, double seconds)
        {
            for (const double end = time + seconds; time < end;)
            {
                time += Frame;
                motion.Update(armor, time);
            }
        }
    }

    TEST(ArmorBarMotionTests, ShowsFullArmorAtTheStart)
    {
        ArmorBarMotion motion;
        motion.Update(100.0f, 0.0);

        for (const ArmorBarMotion::Cell& cell : motion.FindCells())
        {
            EXPECT_FLOAT_EQ(cell.fill, 1.0f);
            EXPECT_FLOAT_EQ(cell.jump, 0.0f);
        }
        EXPECT_TRUE(motion.GetLostPieces().empty());
        EXPECT_FALSE(motion.IsLow());
    }

    TEST(ArmorBarMotionTests, HitBreaksOneCellThatDisappears)
    {
        ArmorBarMotion motion;
        double time = 0.0;
        motion.Update(100.0f, time);
        time += Frame;
        motion.Update(90.0f, time);

        ASSERT_EQ(motion.GetLostPieces().size(), 1);
        EXPECT_EQ(motion.GetLostPieces().front().cell, 9);
        EXPECT_FLOAT_EQ(motion.GetHitAge(), 0.0f);
        EXPECT_FLOAT_EQ(motion.GetHitPower(), 1.0f);
        EXPECT_FALSE(motion.GetShards().empty());
        EXPECT_FLOAT_EQ(motion.FindCells()[9].fill, 0.0f);
        EXPECT_FLOAT_EQ(motion.FindCells()[8].fill, 1.0f);

        Wait(motion, 90.0f, time, 1.5);
        EXPECT_TRUE(motion.GetLostPieces().empty());
        EXPECT_TRUE(motion.GetShards().empty());
    }

    TEST(ArmorBarMotionTests, StrongHitBreaksPartsOfCells)
    {
        ArmorBarMotion motion;
        motion.Update(100.0f, 0.0);
        motion.Update(75.0f, Frame);

        ASSERT_EQ(motion.GetLostPieces().size(), 3);
        EXPECT_EQ(motion.GetLostPieces().front().cell, 7);
        EXPECT_FLOAT_EQ(motion.GetLostPieces().front().start, 0.5f);
        EXPECT_FLOAT_EQ(motion.GetLostPieces().front().end, 1.0f);
        EXPECT_FLOAT_EQ(motion.FindCells()[7].fill, 0.5f);
    }

    TEST(ArmorBarMotionTests, RepairFillsOneCellAfterAnother)
    {
        ArmorBarMotion motion;
        double time = 0.0;
        motion.Update(50.0f, time);
        Wait(motion, 80.0f, time, 0.2);

        const std::array cells = motion.FindCells();
        EXPECT_FLOAT_EQ(cells[4].fill, 1.0f);
        EXPECT_GT(cells[5].fill, cells[6].fill);
        EXPECT_GT(cells[5].jump, 0.0f);
        EXPECT_FLOAT_EQ(cells[7].fill, 0.0f);
        EXPECT_FLOAT_EQ(cells[8].jump, 0.0f); // Nothing was repaired there

        Wait(motion, 80.0f, time, 1.0);
        EXPECT_FLOAT_EQ(motion.FindCells()[7].fill, 1.0f);
        EXPECT_NEAR(motion.FindCells()[7].jump, 0.0f, 0.001f);
    }

    TEST(ArmorBarMotionTests, NewStartOfTheLevelShowsNoRepair)
    {
        ArmorBarMotion motion;
        motion.Update(20.0f, 8.0);
        motion.Update(0.0f, 9.0);
        motion.Update(100.0f, 0.01);

        EXPECT_FLOAT_EQ(motion.FindCells()[9].fill, 1.0f);
        EXPECT_TRUE(motion.GetLostPieces().empty());
        EXPECT_TRUE(motion.GetShards().empty());
        EXPECT_GT(motion.GetHitAge(), 100.0f);
    }

    TEST(ArmorBarMotionTests, PulsesOnlyWhileLittleArmorIsLeft)
    {
        ArmorBarMotion motion;
        motion.Update(40.0f, 0.1);
        EXPECT_FLOAT_EQ(motion.CalculatePulse(), 0.0f);
        motion.Update(30.0f, 0.2);
        EXPECT_TRUE(motion.IsLow());
        EXPECT_GT(motion.CalculatePulse(), 0.5f);
        motion.Update(0.0f, 0.3);
        EXPECT_TRUE(motion.IsLow());
        EXPECT_FLOAT_EQ(motion.CalculatePulse(), 0.0f);
    }

    TEST(ArmorBarMotionTests, FallsAfterTheEndAndComesBack)
    {
        ArmorBarMotion motion;
        double time = 0.0;
        motion.Update(10.0f, time);
        Wait(motion, 10.0f, time, 1.0);
        EXPECT_FLOAT_EQ(motion.CalculateFall(), 0.0f);

        Wait(motion, 0.0f, time, 0.6);
        EXPECT_FLOAT_EQ(motion.CalculateFall(), 0.0f);
        Wait(motion, 0.0f, time, 1.0);
        EXPECT_FLOAT_EQ(motion.CalculateFall(), 1.0f);

        // A new start.
        time = 0.0;
        motion.Update(100.0f, time);
        EXPECT_FLOAT_EQ(motion.CalculateFall(), 1.0f);
        Wait(motion, 100.0f, time, 0.6);
        EXPECT_FLOAT_EQ(motion.CalculateFall(), 0.0f);
    }
}
