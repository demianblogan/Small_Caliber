#include "Platform/DisplayResolutions.h"

#include <gtest/gtest.h>

#include <vector>

namespace SmallCaliber::Platform
{
    namespace
    {
        constexpr WindowSize Screen{.width = 1920, .height = 1080};
        constexpr WindowSize UsableSize{.width = 1920, .height = 1008};
    }

    TEST(DisplayResolutionsTests, SizesAreSortedWithoutRepetitionsAndTinyOnes)
    {
        const std::vector<WindowSize> modes{{1600, 900}, {1280, 720}, {1600, 900}, {640, 480}, {1024, 768}};

        const DisplayResolutions resolutions = CalculateDisplayResolutions(modes, Screen, UsableSize);

        EXPECT_EQ(resolutions.windowed, (std::vector<WindowSize>{{1024, 768}, {1280, 720}, {1600, 900}}));
    }

    TEST(DisplayResolutionsTests, WindowFitsOnTheScreenWithItsTitleBar)
    {
        const std::vector<WindowSize> modes{{1280, 720}, {1280, 1000}, {1920, 1080}};

        const DisplayResolutions resolutions = CalculateDisplayResolutions(modes, Screen, UsableSize);

        EXPECT_EQ(resolutions.windowed, (std::vector<WindowSize>{{1280, 720}}));
    }

    TEST(DisplayResolutionsTests, BorderlessPictureHasTheShapeOfTheScreen)
    {
        const std::vector<WindowSize> modes{{1024, 768}, {1366, 768}, {1680, 1050}, {1920, 1080}, {3840, 2160}};

        const DisplayResolutions resolutions = CalculateDisplayResolutions(modes, Screen, UsableSize);

        EXPECT_EQ(resolutions.borderless, (std::vector<WindowSize>{{1366, 768}, {1920, 1080}}));
    }

    TEST(DisplayResolutionsTests, DefaultWindowLeavesRoomAround)
    {
        const std::vector<WindowSize> modes{{1024, 768}, {1280, 720}, {1400, 700}, {1600, 900}};

        EXPECT_EQ(CalculateDisplayResolutions(modes, Screen, UsableSize).defaultWindowed, (WindowSize{1280, 720}));
    }

    TEST(DisplayResolutionsTests, MonitorWithoutModesStillGivesSizes)
    {
        const DisplayResolutions resolutions = CalculateDisplayResolutions({}, Screen, UsableSize);

        EXPECT_TRUE(resolutions.windowed.empty());
        EXPECT_EQ(resolutions.borderless, (std::vector<WindowSize>{Screen}));
        EXPECT_EQ(resolutions.defaultWindowed, (WindowSize{1440, 756}));
    }

    TEST(DisplayResolutionsTests, UnavailableSizeIsReplacedByTheDefault)
    {
        const std::vector<WindowSize> available{{1280, 720}, {1600, 900}};
        constexpr WindowSize Default{.width = 1280, .height = 720};

        EXPECT_EQ(ChooseResolution(available, {1600, 900}, Default), (WindowSize{1600, 900}));
        EXPECT_EQ(ChooseResolution(available, {2560, 1440}, Default), Default);
        EXPECT_EQ(ChooseResolution(available, {}, Default), Default);
    }
}
