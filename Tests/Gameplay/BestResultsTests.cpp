#include "Core/Files/TextFile.h"
#include "Gameplay/BestResults.h"

#include <gtest/gtest.h>

#include <filesystem>
#include <string>
#include <vector>

namespace SmallCaliber::Gameplay
{
    namespace
    {
        // A folder of its own for every test, because they run at the same time.
        class BestResultsFileTests : public testing::Test
        {
        protected:
            void SetUp() override
            {
                m_directory =
                    std::filesystem::temp_directory_path() /
                    (std::string("SmallCaliberResults") + testing::UnitTest::GetInstance()->current_test_info()->name());
                std::filesystem::remove_all(m_directory);
            }

            void TearDown() override
            {
                std::filesystem::remove_all(m_directory);
            }

            std::filesystem::path GetPath() const
            {
                return m_directory / "BestResults.json";
            }

            std::filesystem::path m_directory;
        };
    }

    TEST(BestResultsTests, KeepsTheBestOfEveryTry)
    {
        BestResults results;
        EXPECT_FALSE(AddResult(results, "Camp", LevelResult{.isWon = false, .time = 5.0}, {}));
        EXPECT_TRUE(results.empty());

        EXPECT_TRUE(AddResult(results, "Camp", LevelResult{.isWon = true, .time = 90.7}, {.isFast = true}));
        EXPECT_TRUE(AddResult(results, "Camp", LevelResult{.isWon = true, .time = 200.0}, {.isUntouched = true}));
        EXPECT_EQ(results.at("Camp"), (BestResult{.seconds = 90, .stars = {.isFast = true, .isUntouched = true}}));

        EXPECT_FALSE(AddResult(results, "Camp", LevelResult{.isWon = true, .time = 95.0}, {.isFast = true}));
        EXPECT_TRUE(AddResult(results, "Camp", LevelResult{.isWon = true, .time = 80.0}, {}));
        EXPECT_EQ(results.at("Camp").seconds, 80);
        EXPECT_TRUE(results.at("Camp").stars.isFast);
    }

    TEST(BestResultsTests, GameGoesOnWithTheFirstLevelThatWasNotWon)
    {
        const std::vector<std::string> campaign{"Camp", "River", "Sea"};

        EXPECT_EQ(FindLevelToPlay(campaign, {}), "Camp");
        EXPECT_EQ(FindLevelToPlay(campaign, {{"Camp", {}}, {"Sea", {}}}), "River");
        EXPECT_EQ(FindLevelToPlay(campaign, {{"Camp", {}}, {"River", {}}, {"Sea", {}}}), "Sea");
    }

    TEST(BestResultsTests, SurvivesTheWayThroughTheFile)
    {
        const BestResults results{{"Camp", {.seconds = 80, .stars = {.isAdditionalDone = true}}}, {"River", {.seconds = 7}}};

        const ParsedResults parsed = ParseBestResults(ConvertToJSON(results));

        EXPECT_EQ(parsed.mistake, "");
        EXPECT_EQ(parsed.results, results);
    }

    TEST(BestResultsTests, MistakeInOneLevelDoesNotHarmTheOthers)
    {
        const ParsedResults parsed =
            ParseBestResults(R"({"levels": {"Camp": {"best_seconds": -1}, "River": {"best_seconds": 7}, "Sea": 5}})");

        EXPECT_NE(parsed.mistake, "");
        EXPECT_EQ(parsed.results, (BestResults{{"River", {.seconds = 7}}}));
        EXPECT_NE(ParseBestResults("").mistake, "");
        EXPECT_NE(ParseBestResults("[]").mistake, "");
    }

    TEST_F(BestResultsFileTests, NextRunKnowsTheResults)
    {
        BestResultsFile(GetPath()).Add("Camp", LevelResult{.isWon = true, .time = 80.0}, {});

        BestResultsFile file(GetPath());
        EXPECT_EQ(file.GetResults().at("Camp").seconds, 80);

        file.Reset();
        EXPECT_TRUE(file.GetResults().empty());
        EXPECT_TRUE(BestResultsFile(GetPath()).GetResults().empty());
    }

    TEST_F(BestResultsFileTests, BrokenFileIsKeptUnderAnotherName)
    {
        ASSERT_TRUE(Core::WriteTextFile(GetPath(), "{\"levels\": ").has_value());

        BestResultsFile file(GetPath());
        EXPECT_TRUE(file.GetResults().empty());
        file.Add("Camp", LevelResult{.isWon = true, .time = 80.0}, {});

        EXPECT_EQ(Core::ReadTextFile(m_directory / "BestResults.broken.json"), "{\"levels\": ");
        EXPECT_EQ(BestResultsFile(GetPath()).GetResults().size(), 1U);
    }

    TEST_F(BestResultsFileTests, WithoutAPathNothingIsKept)
    {
        BestResultsFile file{std::filesystem::path()};
        file.Add("Camp", LevelResult{.isWon = true, .time = 80.0}, {});

        EXPECT_TRUE(file.GetResults().empty());
    }
}
