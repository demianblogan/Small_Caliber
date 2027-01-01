#include "UI/MissionNoteMotion.h"

#include <gtest/gtest.h>

#include <vector>

namespace SmallCaliber::UI
{
    using Gameplay::MissionResult;
    using Gameplay::MissionState;

    namespace
    {
        constexpr double Frame = 1.0 / 60.0;

        // A level with six enemies and a mission that the player learns of later.
        struct Note
        {
            Note()
            {
                motion.Update(missions, time);
            }

            void Wait(double seconds)
            {
                for (const double end = time + seconds; time < end;)
                {
                    time += Frame;
                    motion.Update(missions, time);
                }
            }

            std::vector<MissionState> missions{{.title = "Destroy", .total = 6}, {.title = "Return", .isHidden = true}};
            double time = 0.0;
            MissionNoteMotion motion;
        };
    }

    TEST(MissionNoteMotionTests, FliesIntoTheCornerAndHides)
    {
        Note note;
        note.Wait(2.9);
        EXPECT_FLOAT_EQ(note.motion.CalculateFlight(), 0.0f);
        EXPECT_FLOAT_EQ(note.motion.CalculateArrival(), 1.0f);

        note.Wait(1.2);
        EXPECT_FLOAT_EQ(note.motion.CalculateFlight(), 1.0f);
        EXPECT_FLOAT_EQ(note.motion.CalculateOpening(), 1.0f);

        note.Wait(1.2);
        EXPECT_FLOAT_EQ(note.motion.CalculateOpening(), 0.0f);
    }

    TEST(MissionNoteMotionTests, LooksOutBeforeItWritesAChange)
    {
        Note note;
        note.Wait(6.0);
        note.missions[0].count = 1;
        note.Wait(0.2);
        EXPECT_EQ(note.motion.GetEntries()[0].FormatNumber(), "0/6");

        // The next enemy is destroyed before the note has come out.
        note.missions[0].count = 2;
        note.Wait(0.5);
        EXPECT_EQ(note.motion.GetEntries()[0].FormatNumber(), "2/6");
        EXPECT_FLOAT_EQ(note.motion.CalculateOpening(), 1.0f);

        note.Wait(3.5);
        EXPECT_FLOAT_EQ(note.motion.CalculateOpening(), 0.0f);
    }

    TEST(MissionNoteMotionTests, NewMissionComesAfterTheTick)
    {
        Note note;
        note.Wait(6.0);
        ASSERT_EQ(note.motion.GetEntries().size(), 1);

        note.missions[0].count = 6;
        note.missions[0].result = MissionResult::Done;
        note.missions[1].isHidden = false;
        note.Wait(0.8);
        ASSERT_EQ(note.motion.GetEntries().size(), 2);
        EXPECT_TRUE(note.motion.GetEntries()[0].IsOver());
        EXPECT_LT(note.motion.GetEntries()[1].appearAge, 0.0f);

        note.Wait(0.8);
        EXPECT_GT(note.motion.GetEntries()[1].appearAge, 0.0f);
    }

    TEST(MissionNoteMotionTests, PlayerOpensAndClosesIt)
    {
        Note note;
        note.motion.Toggle(); // Does not want to read any longer
        note.Wait(1.0);
        EXPECT_FLOAT_EQ(note.motion.CalculateFlight(), 1.0f);

        note.Wait(3.0);
        note.motion.Toggle();
        note.Wait(20.0);
        EXPECT_FLOAT_EQ(note.motion.CalculateOpening(), 1.0f);

        note.motion.Toggle();
        note.Wait(1.0);
        EXPECT_FLOAT_EQ(note.motion.CalculateOpening(), 0.0f);

        // One press also closes a note that has looked out by itself.
        note.missions[0].count = 1;
        note.Wait(1.0);
        note.motion.Toggle();
        note.Wait(1.0);
        EXPECT_FLOAT_EQ(note.motion.CalculateOpening(), 0.0f);
    }

    TEST(MissionNoteMotionTests, NewStartShowsItAgain)
    {
        Note note;
        note.missions[0].count = 3;
        note.Wait(8.0);

        note.missions[0].count = 0;
        note.time = 0.0;
        note.motion.Update(note.missions, note.time);
        EXPECT_FLOAT_EQ(note.motion.CalculateFlight(), 0.0f);
        EXPECT_EQ(note.motion.GetEntries()[0].FormatNumber(), "0/6");
    }

    TEST(MissionNoteMotionTests, TimeIsWrittenInMinutesAndSeconds)
    {
        MissionNoteMotion::Entry entry{.secondsLeft = 230.2f};
        EXPECT_EQ(entry.FormatNumber(), "3:51");
        entry.secondsLeft = 8.5f;
        EXPECT_EQ(entry.FormatNumber(), "0:09");
        entry.secondsLeft = -1.0f;
        EXPECT_EQ(entry.FormatNumber(), "0:00");
        entry.secondsLeft.reset();
        EXPECT_EQ(entry.FormatNumber(), "");
    }
}
