#include "Gameplay/LevelResult.h"

#include <gtest/gtest.h>

#include <optional>
#include <vector>

namespace SmallCaliber::Gameplay
{
    TEST(LevelResultTests, LevelIsWonWhenAllMainMissionsAreDone)
    {
        std::vector<MissionState> missions(3);
        missions[2].isAdditional = true;
        EXPECT_EQ(FindOutcome(missions, true), std::nullopt);

        missions[0].result = MissionResult::Done;
        EXPECT_EQ(FindOutcome(missions, true), std::nullopt);

        missions[1].result = MissionResult::Done;
        EXPECT_EQ(FindOutcome(missions, true), true);
    }

    TEST(LevelResultTests, LevelIsLostWithTheLastPlayerOrAMainMission)
    {
        std::vector<MissionState> missions(2);
        missions[1].isAdditional = true;
        EXPECT_EQ(FindOutcome(missions, false), false);

        missions[1].result = MissionResult::Failed;
        EXPECT_EQ(FindOutcome(missions, true), std::nullopt);

        missions[0].result = MissionResult::Failed;
        EXPECT_EQ(FindOutcome(missions, true), false);
    }

    TEST(LevelResultTests, LevelWithoutMainMissionsCannotBeWon)
    {
        std::vector<MissionState> missions;
        EXPECT_EQ(FindOutcome(missions, true), std::nullopt);

        missions.push_back(MissionState{.isAdditional = true, .result = MissionResult::Done});
        EXPECT_EQ(FindOutcome(missions, true), std::nullopt);
    }

    TEST(LevelResultTests, StarsAreGivenForTheirReasons)
    {
        std::vector<MissionState> missions{MissionState{.result = MissionResult::Done}};
        LevelResult result{.isWon = true, .time = 120.9, .starSeconds = 120};
        EXPECT_TRUE(FindStars(result, missions).isFast);
        EXPECT_TRUE(FindStars(result, missions).isUntouched);
        EXPECT_FALSE(FindStars(result, missions).isAdditionalDone); // There was none

        missions.push_back(MissionState{.isAdditional = true, .result = MissionResult::Done});
        EXPECT_TRUE(FindStars(result, missions).isAdditionalDone);
        missions.push_back(MissionState{.isAdditional = true});
        EXPECT_FALSE(FindStars(result, missions).isAdditionalDone);

        result.time = 121.0;
        result.counts.hitsTaken = 1;
        EXPECT_FALSE(FindStars(result, missions).isFast);
        EXPECT_FALSE(FindStars(result, missions).isUntouched);

        result.time = 1.0;
        result.starSeconds.reset();
        EXPECT_FALSE(FindStars(result, missions).isFast);
    }

    TEST(LevelResultTests, LostLevelHasNoStars)
    {
        const std::vector<MissionState> missions{MissionState{.isAdditional = true, .result = MissionResult::Done}};
        const LevelStars stars = FindStars(LevelResult{.time = 1.0, .starSeconds = 120}, missions);
        EXPECT_FALSE(stars.isFast);
        EXPECT_FALSE(stars.isUntouched);
        EXPECT_FALSE(stars.isAdditionalDone);
    }

    TEST(LevelResultTests, AccuracyIsInPercent)
    {
        EXPECT_EQ(BattleCounts{}.CalculateAccuracy(), 0);
        EXPECT_EQ((BattleCounts{.shots = 9, .hits = 7}.CalculateAccuracy()), 77);
        EXPECT_EQ((BattleCounts{.shots = 7, .hits = 7}.CalculateAccuracy()), 100);
    }
}
