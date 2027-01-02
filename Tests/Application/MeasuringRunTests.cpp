#include "Application/MeasuringRun.h"
#include "Core/Files/TextFile.h"

#include <gtest/gtest.h>

#include <chrono>
#include <filesystem>
#include <string>
#include <vector>

namespace SmallCaliber
{
    using namespace std::chrono_literals;

    // Uses a folder in the temporary folder of Windows and deletes it after the test.
    class MeasuringRunTests : public testing::Test
    {
    protected:
        void TearDown() override
        {
            std::filesystem::remove_all(m_directory);
        }

        // Plays one step with one tick in every frame. Returns the names of the pictures.
        static std::vector<std::string> PlayStep(MeasuringRun& run, const MeasuringRun::FrameResult& result)
        {
            std::vector<std::string> pictures;
            EXPECT_TRUE(run.TakeStepStart());
            do
            {
                run.FinishTick();
                if (const auto path = run.TakePicturePath(); path.has_value())
                    pictures.push_back(path->filename().string());
                run.FinishFrame(result);
            } while (!run.IsFinished() && !run.TakeStepStart());

            return pictures;
        }

        // Every test runs in its own process, several at a time, so each needs its own name.
        const std::filesystem::path m_directory =
            std::filesystem::temp_directory_path() /
            (std::string("SmallCaliber") + testing::UnitTest::GetInstance()->current_test_info()->name());
        const MeasuredComputer m_computer{.videoCard = "Test card", .processor = "Test processor"};
        const MeasuredLevel m_level{.name = "Test level"};
    };

    TEST_F(MeasuringRunTests, StepIsMeasuredAndPhotographed)
    {
        MeasuringRun run(m_directory, m_computer, m_level, {MeasuringStep{.name = "TAA"}});

        const std::vector<std::string> pictures =
            PlayStep(run, MeasuringRun::FrameResult{.measurement = {.frame = 10ms, .processor = 1ms, .videoCard = 9ms}});

        const std::vector<std::string> expected{"01 TAA start.png", "01 TAA driving.png", "01 TAA standing.png",
                                                "01 TAA standing, next frame.png"};
        EXPECT_EQ(pictures, expected);
        EXPECT_TRUE(run.IsFinished());

        const auto report = Core::ReadTextFile(m_directory / "Report.txt");
        ASSERT_TRUE(report.has_value());
        EXPECT_TRUE(report->contains("Test card"));
        EXPECT_TRUE(report->contains("Test level"));
        EXPECT_TRUE(report->contains("100.0"));
        EXPECT_TRUE(report->contains("Finished:   yes"));
    }

    TEST_F(MeasuringRunTests, ModeThatDoesNotWorkIsSkipped)
    {
        MeasuringRun run(m_directory, m_computer, m_level, {MeasuringStep{.name = "Broken"}, MeasuringStep{.name = "TAA"}});

        EXPECT_TRUE(run.TakeStepStart());
        run.FinishFrame(MeasuringRun::FrameResult{.isModeAvailable = false});

        EXPECT_EQ(run.GetStep().name, "TAA");
        const auto report = Core::ReadTextFile(m_directory / "Report.txt");
        ASSERT_TRUE(report.has_value());
        EXPECT_TRUE(report->contains("does not work here"));
        EXPECT_TRUE(report->contains("Finished:   no"));
    }

    TEST_F(MeasuringRunTests, EveryPresetOfDLSSIsMeasuredWithBothModels)
    {
        std::vector<std::string> names;
        for (const MeasuringStep& step : CreateMeasuringSteps())
            if (step.antiAliasing == Renderer::AntiAliasing::DLSS)
                names.push_back(step.name);

        const std::vector<std::string> expected{
            "DLSS DLAA (100%), convolutional",
            "DLSS Quality (67%), convolutional",
            "DLSS Balanced (58%), convolutional",
            "DLSS Performance (50%), convolutional",
            "DLSS Ultra performance (33%), convolutional",
            "DLSS DLAA (100%), transformer",
            "DLSS Quality (67%), transformer",
            "DLSS Balanced (58%), transformer",
            "DLSS Performance (50%), transformer",
            "DLSS Ultra performance (33%), transformer",
        };
        EXPECT_EQ(names, expected);
    }

    TEST_F(MeasuringRunTests, ModesAreChosenByTheStartOfTheirNames)
    {
        const auto all = ChooseMeasuringSteps(CreateMeasuringSteps(), "");
        const auto off = ChooseMeasuringSteps(CreateMeasuringSteps(), "Off");
        const auto upscaled = ChooseMeasuringSteps(CreateMeasuringSteps(), "DLSS");

        ASSERT_TRUE(all.has_value());
        EXPECT_EQ(all->size(), CreateMeasuringSteps().size());
        ASSERT_TRUE(off.has_value());
        ASSERT_EQ(off->size(), 1u);
        EXPECT_EQ(off->front().antiAliasing, Renderer::AntiAliasing::Off);
        ASSERT_TRUE(upscaled.has_value());
        EXPECT_EQ(upscaled->size(), 10u);
        EXPECT_FALSE(ChooseMeasuringSteps(CreateMeasuringSteps(), "off").has_value());
    }

    TEST_F(MeasuringRunTests, TankDrivesToTheMiddleOfOtherLevels)
    {
        // At the lower edge, a little to the right.
        const glm::vec2 way = FindWayToMiddle(glm::vec2(30.0f, 40.0f));
        EXPECT_FLOAT_EQ(way.x, -0.6f);
        EXPECT_FLOAT_EQ(way.y, 0.8f);
        EXPECT_EQ(FindWayToMiddle(glm::vec2(0.0f)), glm::vec2(0.0f, 1.0f));

        MeasuringRun run(m_directory, m_computer, MeasuredLevel{.name = "Test level", .wayToMiddle = way},
                         {MeasuringStep{.name = "TAA"}});
        EXPECT_EQ(run.GetControls().moveDirection, glm::vec2(0.0f));

        for (int tick = 0; tick < MeasuringRun::WarmUpTicks; ++tick)
            run.FinishTick();
        EXPECT_EQ(run.GetControls().moveDirection, way);

        for (int tick = 0; tick < MeasuringRun::MeasuredTicks; ++tick)
            run.FinishTick();
        EXPECT_EQ(run.GetControls().moveDirection, glm::vec2(0.0f));
    }

    TEST_F(MeasuringRunTests, EnemiesExplodeOnlyInABattleAndUntilTheEndOfTheDrive)
    {
        const auto count = [this](bool isBattle)
        {
            MeasuringRun run(m_directory, m_computer, MeasuredLevel{.name = "Test level", .isBattle = isBattle},
                             {MeasuringStep{.name = "Off"}});
            int explosions = 0;
            for (int tick = 0; tick < 1000; ++tick)
            {
                explosions += run.IsEnemyExploding() ? 1 : 0;
                run.FinishTick();
            }

            return explosions;
        };

        EXPECT_EQ(count(false), 0);
        EXPECT_EQ(count(true), 6);
    }

    TEST_F(MeasuringRunTests, TankFiresOnlyIfItShouldAndUntilItStops)
    {
        const MeasuringRun peaceful(m_directory, m_computer, m_level, {MeasuringStep{.name = "Off"}});
        MeasuringRun shooting(m_directory, m_computer, MeasuredLevel{.name = "Test level", .isShooting = true},
                              {MeasuringStep{.name = "Off"}});

        EXPECT_FALSE(peaceful.GetControls().isFiring);
        EXPECT_TRUE(shooting.GetControls().isFiring);

        for (int tick = 0; tick < MeasuringRun::WarmUpTicks + MeasuringRun::MeasuredTicks; ++tick)
            shooting.FinishTick();
        EXPECT_FALSE(shooting.GetControls().isFiring);
    }

    TEST_F(MeasuringRunTests, TankDrivesOnlyWhileItIsMeasured)
    {
        MeasuringRun run(m_directory, m_computer, m_level, {MeasuringStep{.name = "TAA"}});
        EXPECT_EQ(run.GetControls().moveDirection, glm::vec2(0.0f));

        for (int tick = 0; tick < MeasuringRun::WarmUpTicks; ++tick)
            run.FinishTick();
        EXPECT_NE(run.GetControls().moveDirection, glm::vec2(0.0f));

        for (int tick = 0; tick < MeasuringRun::MeasuredTicks; ++tick)
            run.FinishTick();
        EXPECT_EQ(run.GetControls().moveDirection, glm::vec2(0.0f));
    }
}
