#include "Renderer/PostEffectSettings.h"

#include <gtest/gtest.h>

namespace SmallCaliber::Renderer
{
    TEST(PostEffectSettingsTests, SharpeningIsUsedOnlyWithAntiAliasing)
    {
        constexpr PostEffectSettings Settings{.sharpness = 70, .sharpnessWithDLSS = 20};

        EXPECT_EQ(GetUsedSharpness(Settings, AntiAliasing::Off), 0);
        EXPECT_EQ(GetUsedSharpness(Settings, AntiAliasing::TAA), 70);
        EXPECT_EQ(GetUsedSharpness(Settings, AntiAliasing::FSR), 70);
        EXPECT_EQ(GetUsedSharpness(Settings, AntiAliasing::DLSS), 20);
    }
}
