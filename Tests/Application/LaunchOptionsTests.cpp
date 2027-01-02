#include "Application/LaunchOptions.h"

#include <gtest/gtest.h>

#include <array>

namespace SmallCaliber
{
    TEST(LaunchOptionsTests, WithoutArgumentsNothingIsChosen)
    {
        const auto options = ParseLaunchOptions({});

        ASSERT_TRUE(options.has_value());
        EXPECT_TRUE(options->settingsPath.empty());
        EXPECT_FALSE(options->isMeasuring);
        EXPECT_FALSE(options->isTakingPicture);
        EXPECT_FALSE(options->isEditorOpen);
        EXPECT_FALSE(options->isSceneHeavy);
        EXPECT_TRUE(options->levelName.empty());
    }

    TEST(LaunchOptionsTests, PictureCanBeTaken)
    {
        constexpr std::array Arguments{L"--level", L"Zigzag", L"--picture"};
        constexpr std::array WithMeasuring{L"--picture", L"--measure"};

        const auto options = ParseLaunchOptions(Arguments);

        ASSERT_TRUE(options.has_value());
        EXPECT_TRUE(options->isTakingPicture);
        EXPECT_FALSE(ParseLaunchOptions(WithMeasuring).has_value());
    }

    TEST(LaunchOptionsTests, EditorCanBeOpened)
    {
        constexpr std::array Arguments{L"--editor", L"--level", L"Zigzag"};
        constexpr std::array WithMeasuring{L"--editor", L"--measure"};
        constexpr std::array WithPicture{L"--editor", L"--picture"};

        const auto options = ParseLaunchOptions(Arguments);

        ASSERT_TRUE(options.has_value());
        EXPECT_TRUE(options->isEditorOpen);
        EXPECT_FALSE(ParseLaunchOptions(WithMeasuring).has_value());
        EXPECT_FALSE(ParseLaunchOptions(WithPicture).has_value());
    }

    TEST(LaunchOptionsTests, LevelCanBeChosen)
    {
        constexpr std::array Arguments{L"--level", L"Zigzag", L"--measure"};
        constexpr std::array WithoutName{L"--level"};

        const auto options = ParseLaunchOptions(Arguments);

        ASSERT_TRUE(options.has_value());
        EXPECT_EQ(options->levelName, "Zigzag");
        EXPECT_TRUE(options->isMeasuring);
        EXPECT_FALSE(ParseLaunchOptions(WithoutName).has_value());
    }

    TEST(LaunchOptionsTests, MeasuringUsesNoOtherSettings)
    {
        constexpr std::array Measuring{L"--measure"};
        constexpr std::array WithSettings{L"--measure", L"--settings", L"Test.json"};

        const auto options = ParseLaunchOptions(Measuring);

        ASSERT_TRUE(options.has_value());
        EXPECT_TRUE(options->isMeasuring);
        EXPECT_FALSE(ParseLaunchOptions(WithSettings).has_value());
    }

    TEST(LaunchOptionsTests, SingleModeCanBeMeasured)
    {
        constexpr std::array Arguments{L"--measure", L"--mode", L"FSR Quality"};
        constexpr std::array WithoutName{L"--measure", L"--mode"};
        constexpr std::array WithoutMeasuring{L"--mode", L"Off"};

        const auto options = ParseLaunchOptions(Arguments);

        ASSERT_TRUE(options.has_value());
        EXPECT_EQ(options->measuredMode, "FSR Quality");
        EXPECT_FALSE(ParseLaunchOptions(WithoutName).has_value());
        EXPECT_FALSE(ParseLaunchOptions(WithoutMeasuring).has_value());
    }

    TEST(LaunchOptionsTests, HeavySceneCanBeMeasured)
    {
        constexpr std::array Arguments{L"--measure", L"--heavy-scene"};

        const auto options = ParseLaunchOptions(Arguments);

        ASSERT_TRUE(options.has_value());
        EXPECT_TRUE(options->isMeasuring);
        EXPECT_TRUE(options->isSceneHeavy);
    }

    TEST(LaunchOptionsTests, ShootingCanBeMeasured)
    {
        constexpr std::array Arguments{L"--measure", L"--shooting"};
        constexpr std::array WithoutMeasuring{L"--shooting"};

        const auto options = ParseLaunchOptions(Arguments);

        ASSERT_TRUE(options.has_value());
        EXPECT_TRUE(options->isShooting);
        EXPECT_FALSE(ParseLaunchOptions(WithoutMeasuring).has_value());
    }

    TEST(LaunchOptionsTests, BattleCanBeMeasuredFromNear)
    {
        constexpr std::array Arguments{L"--measure", L"--battle", L"--near"};
        constexpr std::array NearWithoutMeasuring{L"--near"};
        constexpr std::array WithHeavyScene{L"--battle", L"--heavy-scene"};

        const auto options = ParseLaunchOptions(Arguments);

        ASSERT_TRUE(options.has_value());
        EXPECT_TRUE(options->isBattle);
        EXPECT_TRUE(options->isCameraNear);
        EXPECT_FALSE(ParseLaunchOptions(NearWithoutMeasuring).has_value());
        EXPECT_FALSE(ParseLaunchOptions(WithHeavyScene).has_value());
    }

    TEST(LaunchOptionsTests, SettingsFileMayHaveSpacesAndAnyLetters)
    {
        constexpr std::array Arguments{L"--settings", L"C:/My \u0422\u0430\u043D\u043A/Test.json"};

        const auto options = ParseLaunchOptions(Arguments);

        ASSERT_TRUE(options.has_value());
        EXPECT_EQ(options->settingsPath, L"C:/My \u0422\u0430\u043D\u043A/Test.json");
    }

    TEST(LaunchOptionsTests, MistakesAreReported)
    {
        constexpr std::array Unknown{L"--setings", L"Test.json"};
        constexpr std::array WithoutFile{L"--settings"};

        EXPECT_FALSE(ParseLaunchOptions(Unknown).has_value());
        EXPECT_FALSE(ParseLaunchOptions(WithoutFile).has_value());
    }
}
