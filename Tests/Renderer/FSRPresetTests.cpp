#include "Renderer/FSRPreset.h"

#include <gtest/gtest.h>

namespace SmallCaliber::Renderer
{
    TEST(FSRPresetTests, SceneHasTheSizesOfAMD)
    {
        constexpr Platform::WindowSize Picture{.width = 1920, .height = 1080};
        constexpr Platform::WindowSize Quality{.width = 1280, .height = 720};
        constexpr Platform::WindowSize Balanced{.width = 1129, .height = 635};
        constexpr Platform::WindowSize Performance{.width = 960, .height = 540};
        constexpr Platform::WindowSize UltraPerformance{.width = 640, .height = 360};

        EXPECT_EQ(CalculateSceneSize(FSRPreset::NativeAA, Picture), Picture);
        EXPECT_EQ(CalculateSceneSize(FSRPreset::Quality, Picture), Quality);
        EXPECT_EQ(CalculateSceneSize(FSRPreset::Balanced, Picture), Balanced);
        EXPECT_EQ(CalculateSceneSize(FSRPreset::Performance, Picture), Performance);
        EXPECT_EQ(CalculateSceneSize(FSRPreset::UltraPerformance, Picture), UltraPerformance);
    }

    TEST(FSRPresetTests, SceneOfATinyWindowIsNotEmpty)
    {
        constexpr Platform::WindowSize Pixel{.width = 1, .height = 1};

        EXPECT_EQ(CalculateSceneSize(FSRPreset::UltraPerformance, Pixel), Pixel);
    }

    TEST(FSRPresetTests, PercentIsRounded)
    {
        EXPECT_EQ(CalculateScenePercent(FSRPreset::NativeAA), 100);
        EXPECT_EQ(CalculateScenePercent(FSRPreset::Quality), 67);
        EXPECT_EQ(CalculateScenePercent(FSRPreset::Balanced), 59);
        EXPECT_EQ(CalculateScenePercent(FSRPreset::Performance), 50);
        EXPECT_EQ(CalculateScenePercent(FSRPreset::UltraPerformance), 33);
    }
}
