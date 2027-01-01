#include "UI/LevelReport.h"
#include "UI/LevelReportLayout.h"

#include <gtest/gtest.h>

#include <optional>
#include <string_view>
#include <vector>

namespace SmallCaliber::UI
{
    using Gameplay::MissionState;

    namespace
    {
        // Every byte is half as wide as high.
        float Measure(std::string_view text, float size)
        {
            return static_cast<float>(text.size()) * size * 0.5f;
        }
    }

    TEST(LevelReportTests, MainAndAdditionalMissionsAreApart)
    {
        const std::vector<MissionState> missions{MissionState{.title = "Extra", .isAdditional = true},
                                                 MissionState{.title = "First"}, MissionState{.title = "Second"},
                                                 MissionState{.title = "Secret", .isAdditional = true, .isHidden = true}};
        const LevelReportLayout layout = CreateLevelReportLayout(missions, Measure);

        ASSERT_EQ(layout.sections.size(), 2u);
        EXPECT_FALSE(layout.sections[0].isAdditional);
        ASSERT_EQ(layout.sections[0].rows.size(), 2u);
        EXPECT_EQ(layout.sections[0].rows[0].mission, 1u);
        EXPECT_EQ(layout.sections[0].rows[1].mission, 2u);
        EXPECT_TRUE(layout.sections[1].isAdditional);
        ASSERT_EQ(layout.sections[1].rows.size(), 1u); // Nobody has to learn of the secret one from the report
        EXPECT_GT(layout.sections[1].headingPlace.y, layout.sections[0].dividerTop);
        EXPECT_GT(layout.firstStatistic, layout.sections[1].dividerTop);
        EXPECT_GT(layout.height, layout.endTop);
    }

    TEST(LevelReportTests, LongTitleMakesRoomForItself)
    {
        std::vector<MissionState> missions(2);
        missions[0].title = "First";
        missions[1].title = "Second";
        const LevelReportLayout usual = CreateLevelReportLayout(missions, Measure);

        missions[0].title = "Bring the prisoner to the exit before the enemies blow up the last bridge";
        const LevelReportLayout longer = CreateLevelReportLayout(missions, Measure);
        const LevelReportLayout::Row& row = longer.sections[0].rows[0];
        ASSERT_GT(row.lines.size(), 1u);
        for (const std::string& line : row.lines)
            EXPECT_LE(row.textPlace.x + Measure(line, row.textSize), LevelReportLayout::Width - LevelReportLayout::Margin);
        EXPECT_GT(longer.sections[0].rows[1].textPlace.y, usual.sections[0].rows[1].textPlace.y);
        EXPECT_GT(longer.height, usual.height);
    }

    TEST(LevelReportTests, LevelWithoutMissionsHasOnlyStatistics)
    {
        EXPECT_TRUE(CreateLevelReportLayout({}, Measure).sections.empty());
    }

    TEST(LevelReportTests, ComesAMomentAfterTheEnd)
    {
        EXPECT_EQ(FindLevelReportAge(std::nullopt, 100.0), std::nullopt);

        const std::optional<Gameplay::LevelResult> result(Gameplay::LevelResult{.time = 60.0});
        EXPECT_EQ(FindLevelReportAge(result, 61.0), std::nullopt);
        const std::optional<float> age = FindLevelReportAge(result, 63.0);
        ASSERT_TRUE(age.has_value());
        EXPECT_FLOAT_EQ(*age, 1.0f);
    }
}
