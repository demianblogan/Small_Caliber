#include "Renderer/AntiAliasing.h"

#include <gtest/gtest.h>

namespace SmallCaliber::Renderer
{
    TEST(AntiAliasingTests, OnlyLibrariesCanBeMissing)
    {
        constexpr AntiAliasingSupport Nothing{.isFSRAvailable = false, .isDLSSAvailable = false};
        constexpr AntiAliasingSupport OnlyFSR{.isFSRAvailable = true, .isDLSSAvailable = false};

        EXPECT_TRUE(Nothing.IsAvailable(AntiAliasing::Off));
        EXPECT_TRUE(Nothing.IsAvailable(AntiAliasing::TAA));
        EXPECT_FALSE(Nothing.IsAvailable(AntiAliasing::FSR));
        EXPECT_FALSE(Nothing.IsAvailable(AntiAliasing::DLSS));
        EXPECT_TRUE(OnlyFSR.IsAvailable(AntiAliasing::FSR));
        EXPECT_FALSE(OnlyFSR.IsAvailable(AntiAliasing::DLSS));
    }
}
