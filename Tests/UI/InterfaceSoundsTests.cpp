#include "UI/InterfaceSounds.h"

#include <gtest/gtest.h>

#include <algorithm>
#include <cstddef>
#include <optional>
#include <vector>

namespace SmallCaliber::UI
{
    using Audio::Sound;

    namespace
    {
        std::ptrdiff_t Count(const std::vector<Audio::SoundEvent>& sounds, Sound sound)
        {
            return std::ranges::count(sounds, sound, &Audio::SoundEvent::sound);
        }

        TEST(InterfaceSoundsTests, NoteIsHeardWhenItMovesAndWhenMissionsEnd)
        {
            constexpr double Frame = 1.0 / 60.0;
            std::vector<Gameplay::MissionState> missions{{.title = "Destroy", .total = 6}, {.title = "Defend"}};
            MissionNoteMotion motion;
            InterfaceSounds sounds;
            double time = 0.0;
            const auto wait = [&](double seconds)
            {
                for (const double end = time + seconds; time < end; time += Frame)
                {
                    motion.Update(missions, time);
                    sounds.WatchNote(motion);
                }

                return sounds.Take();
            };

            // The level begins, and the note hides in its corner.
            const std::vector<Audio::SoundEvent> start = wait(7.0);
            EXPECT_EQ(Count(start, Sound::NoteShown), 1);
            EXPECT_EQ(Count(start, Sound::NoteHidden), 1);

            missions[0].result = Gameplay::MissionResult::Done;
            missions[1].result = Gameplay::MissionResult::Failed;
            const std::vector<Audio::SoundEvent> end = wait(10.0);
            EXPECT_EQ(Count(end, Sound::NoteShown), 1);
            EXPECT_EQ(Count(end, Sound::MissionCompleted), 1);
            EXPECT_EQ(Count(end, Sound::MissionFailed), 1);
            EXPECT_EQ(Count(end, Sound::NoteHidden), 1);

            // The same level again: nothing ends, the note only comes back.
            missions[0].result = Gameplay::MissionResult::Open;
            missions[1].result = Gameplay::MissionResult::Open;
            time = 0.0;
            const std::vector<Audio::SoundEvent> again = wait(1.0);
            EXPECT_EQ(again.size(), 1u);
            EXPECT_EQ(Count(again, Sound::NoteShown), 1);
        }

        TEST(InterfaceSoundsTests, ReportIsHeardStepByStep)
        {
            InterfaceSounds sounds;
            sounds.WatchReport(std::nullopt);
            EXPECT_TRUE(sounds.Take().empty());

            sounds.WatchReport(LevelReportState{});
            sounds.WatchReport(LevelReportState{});
            EXPECT_EQ(Count(sounds.Take(), Sound::NoteShown), 1);

            sounds.WatchReport(LevelReportState{.stampAge = 0.01f});
            sounds.WatchReport(LevelReportState{.stampAge = 0.02f});
            const std::vector<Audio::SoundEvent> stamp = sounds.Take();
            EXPECT_EQ(stamp.size(), 1u);
            EXPECT_EQ(Count(stamp, Sound::Stamp), 1);
        }

        TEST(InterfaceSoundsTests, EveryStarSoundsHigher)
        {
            InterfaceSounds sounds;
            sounds.WatchReport(LevelReportState{.stampAge = 1.0f});
            EXPECT_FALSE(sounds.Take().empty()); // The sheet and the stamp

            sounds.WatchReport(LevelReportState{.stampAge = 1.0f, .starCount = 1});
            sounds.WatchReport(LevelReportState{.stampAge = 1.0f, .starCount = 3}); // A frame was slow

            const std::vector<Audio::SoundEvent> stars = sounds.Take();
            ASSERT_EQ(Count(stars, Sound::Star), 3);
            EXPECT_FLOAT_EQ(stars[0].pitch, 1.0f);
            EXPECT_GT(stars[1].pitch, stars[0].pitch);
            EXPECT_GT(stars[2].pitch, stars[1].pitch);
        }

        TEST(InterfaceSoundsTests, ButtonIsHeardWhenMouseComesAndClicks)
        {
            InterfaceSounds sounds;
            sounds.WatchReport(LevelReportState{.stampAge = 1.0f});
            EXPECT_FALSE(sounds.Take().empty()); // The sheet and the stamp

            sounds.WatchReport(LevelReportState{.hoveredButton = ReportButton::Restart, .stampAge = 1.0f});
            sounds.WatchReport(LevelReportState{.hoveredButton = ReportButton::Restart, .stampAge = 1.0f});
            EXPECT_EQ(Count(sounds.Take(), Sound::Hover), 1);

            sounds.WatchReport(LevelReportState{
                .clickedButton = ReportButton::Restart, .hoveredButton = ReportButton::Restart, .stampAge = 1.0f});
            EXPECT_EQ(Count(sounds.Take(), Sound::Button), 1);
        }
    }
}
