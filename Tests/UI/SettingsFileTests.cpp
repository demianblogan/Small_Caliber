#include "Core/Files/TextFile.h"
#include "UI/SettingsFile.h"

#include <gtest/gtest.h>

#include <filesystem>
#include <string>

namespace SmallCaliber::UI
{
    namespace
    {
        const Settings ChangedSettings{
            .display =
                {
                    .screenMode = Platform::ScreenMode::Windowed,
                    .windowedResolution = {.width = 1600, .height = 900},
                    .isVSyncOn = false,
                    .FPSLimit = 120,
                    .performanceDisplay = PerformanceDisplay::FPSOnly,
                    .consoleScale = 125,
                },
            .graphics = {.antiAliasing = Renderer::AntiAliasing::Off,
                         .FSRQuality = Renderer::FSRPreset::Performance,
                         .DLSSQuality = Renderer::DLSSPreset::DLAA,
                         .isGrassVolumetric = false},
            .lighting = {.areShadowsOn = false,
                         .shadowSoftness = 250,
                         .isOcclusionOn = false,
                         .occlusionStrength = 90,
                         .occlusionRadius = 210},
            .postEffects = {.toneCurve = Renderer::ToneCurve::AgX,
                            .sharpness = 80,
                            .sharpnessWithDLSS = 30,
                            .isVignetteOn = false,
                            .isBloomOn = false,
                            .isChromaticAberrationOn = false},
            .gameplay =
                {
                    .aim =
                        {
                            .shape = Gameplay::AimShape::Corners,
                            .position = Gameplay::AimPosition::FacingScreen,
                            .color = Gameplay::AimColor::Blue,
                            .size = 150,
                            .line = Gameplay::BarrelLine::Fading,
                        },
                    .isAimAssistOn = false,
                    .isTapeAlwaysVisible = true,
                    .isCameraShakeOn = false,
                },
            .controls = {.leftDeadZone = 12, .rightDeadZone = 45},
            .logWindow =
                {
                    .isVisible = true,
                    .isAutoScrollOn = false,
                    .opacity = 60,
                    .height = 25,
                    .hiddenLevels = {true, true},
                    .hiddenCategories = {false, false, true},
                },
        };
    }

    TEST(SettingsFileTests, WrittenSettingsAreReadUnchanged)
    {
        EXPECT_EQ(ParseSettings(ConvertToJSON(ChangedSettings)), ChangedSettings);
        EXPECT_EQ(ParseSettings(ConvertToJSON(Settings{})), Settings{});
    }

    TEST(SettingsFileTests, MissingValuesAreDefault)
    {
        EXPECT_EQ(ParseSettings("{}"), Settings{});
        EXPECT_EQ(ParseSettings(R"({"display": {"fps_limit": 60}})"), Settings{.display = {.FPSLimit = 60}});
    }

    TEST(SettingsFileTests, WrongValuesAreDefaultAndTheOthersAreKept)
    {
        const auto settings = ParseSettings(R"({"display": {
            "screen_mode": "Fullscreen",
            "windowed_resolution": {"width": -5, "height": 900},
            "is_vsync_on": 1,
            "fps_limit": 3,
            "show_performance": 7,
            "console_scale_percent": 150
        }})");

        EXPECT_EQ(settings, Settings{.display = {.consoleScale = 150}});
    }

    TEST(SettingsFileTests, WrongGraphicsAreDefault)
    {
        const auto settings = ParseSettings(R"({"graphics": {
            "anti_aliasing": "FSR",
            "fsr_quality": "Fast",
            "is_grass_volumetric": 0
        }})");

        EXPECT_EQ(settings, Settings{.graphics = {.antiAliasing = Renderer::AntiAliasing::FSR}});
    }

    TEST(SettingsFileTests, AntiAliasingOfAnOldFileIsKept)
    {
        const Settings expected{.graphics = {.antiAliasing = Renderer::AntiAliasing::Off}};
        EXPECT_EQ(ParseSettings(R"({"display": {"anti_aliasing": "Off"}})"), expected);

        // The new place wins.
        EXPECT_EQ(ParseSettings(R"({"display": {"anti_aliasing": "FSR"}, "graphics": {"anti_aliasing": "Off"}})"), expected);
    }

    TEST(SettingsFileTests, WrongValuesOfTheConsoleAreDefault)
    {
        // A module that does not exist any more does no harm.
        const auto settings = ParseSettings(R"({"console": {
            "is_visible": "yes",
            "opacity_percent": 0,
            "height_percent": 50,
            "hidden_levels": 3,
            "hidden_modules": ["Audio", 5, "UI"]
        }})");

        Settings expected{.logWindow = {.height = 50}};
        expected.logWindow.hiddenCategories.back() = true;
        EXPECT_EQ(settings, expected);
    }

    TEST(SettingsFileTests, WrongValuesOfTheAimAreDefault)
    {
        const auto settings = ParseSettings(R"({"gameplay": {
            "aim_shape": "Dot",
            "aim_position": 1,
            "aim_color": "Red",
            "aim_size_percent": 1000,
            "barrel_line": null,
            "is_tape_always_visible": 1
        }})");

        EXPECT_EQ(settings, Settings{.gameplay = {.aim = {.color = Gameplay::AimColor::Red}}});
    }

    TEST(SettingsFileTests, WrongLightingIsDefault)
    {
        EXPECT_EQ(ParseSettings(R"({"lighting": {"are_shadows_on": "no", "shadow_softness_percent": 401}})"), Settings{});
        EXPECT_EQ(ParseSettings(R"({"lighting": {"shadow_softness_percent": 0}})"),
                  Settings{.lighting = {.shadowSoftness = 0}});
        EXPECT_EQ(ParseSettings(R"({"lighting": {"occlusion_strength_percent": -1, "occlusion_radius_cm": 29}})"), Settings{});
    }

    TEST(SettingsFileTests, UnknownToneCurveIsDefault)
    {
        EXPECT_EQ(ParseSettings(R"({"post_effects": {"tone_curve": "Linear"}})"), Settings{});
        EXPECT_EQ(ParseSettings(R"({"post_effects": {"tone_curve": "Neutral"}})"),
                  Settings{.postEffects = {.toneCurve = Renderer::ToneCurve::Neutral}});
    }

    TEST(SettingsFileTests, WrongStrengthOfAnEffectIsDefault)
    {
        EXPECT_EQ(ParseSettings(R"({"post_effects": {"sharpness_percent": 101, "is_vignette_on": 5, "is_bloom_on": "yes"}})"),
                  Settings{});

        const Settings limits{.postEffects = {.sharpness = 0, .isVignetteOn = false, .isBloomOn = false}};
        EXPECT_EQ(
            ParseSettings(R"({"post_effects": {"sharpness_percent": 0, "is_vignette_on": false, "is_bloom_on": false}})"),
            limits);
    }

    TEST(SettingsFileTests, WrongDeadZonesAreDefault)
    {
        const auto settings = ParseSettings(R"({"controls": {
            "left_dead_zone_percent": 100,
            "right_dead_zone_percent": 10
        }})");

        EXPECT_EQ(settings, Settings{.controls = {.rightDeadZone = 10}});
    }

    TEST(SettingsFileTests, HugeNumbersAreRejected)
    {
        const auto settings = ParseSettings(R"({"display": {
            "fps_limit": 18446744073709551615,
            "console_scale_percent": 1e300
        }})");

        EXPECT_EQ(settings, Settings{});
    }

    TEST(SettingsFileTests, TextThatIsNotJSONIsReported)
    {
        EXPECT_FALSE(ParseSettings("").has_value());
        EXPECT_FALSE(ParseSettings("{\"display\": ").has_value());
        EXPECT_FALSE(ParseSettings("[1, 2]").has_value());
    }

    // Uses a file in the temporary folder of Windows and deletes it after the test.
    class SettingsFileOnDiskTests : public testing::Test
    {
    protected:
        void TearDown() override
        {
            std::filesystem::remove(m_path);
        }

        // Every test runs in its own process, several at a time, so each needs its own name.
        const std::filesystem::path m_path =
            std::filesystem::temp_directory_path() /
            (std::string("SmallCaliber") + testing::UnitTest::GetInstance()->current_test_info()->name() + ".json");
    };

    TEST_F(SettingsFileOnDiskTests, SettingsOutliveTheGame)
    {
        SettingsFile firstRun(m_path);
        EXPECT_EQ(firstRun.Load(), Settings{});
        firstRun.SaveIfChanged(ChangedSettings);

        SettingsFile secondRun(m_path);
        EXPECT_EQ(secondRun.Load(), ChangedSettings);
    }

    TEST_F(SettingsFileOnDiskTests, BrokenFileStaysUntilSomethingIsChanged)
    {
        ASSERT_TRUE(Core::WriteTextFile(m_path, "broken").has_value());

        SettingsFile file(m_path);
        const Settings settings = file.Load();
        EXPECT_EQ(settings, Settings{});

        file.SaveIfChanged(settings);
        EXPECT_EQ(Core::ReadTextFile(m_path), "broken");

        file.SaveIfChanged(ChangedSettings);
        EXPECT_EQ(Core::ReadTextFile(m_path), ConvertToJSON(ChangedSettings));
    }
}
