#include "Renderer/DeviceFeatures.h"

#include <gtest/gtest.h>

#include <string>
#include <vector>

namespace SmallCaliber::Renderer
{
    TEST(DeviceFeatures, RequiredFeaturesAreEnough)
    {
        EXPECT_TRUE(ListMissingFeatures(RequiredFeatures).empty());
    }

    TEST(DeviceFeatures, BetterCardIsEnough)
    {
        const DeviceFeatures features{
            .featureLevel = D3D_FEATURE_LEVEL_12_2,
            .shaderModel = D3D_SHADER_MODEL_6_8,
            .bindingTier = D3D12_RESOURCE_BINDING_TIER_3,
        };

        EXPECT_TRUE(ListMissingFeatures(features).empty());
    }

    TEST(DeviceFeatures, NamesOnlyWhatIsMissing)
    {
        DeviceFeatures features = RequiredFeatures;
        features.shaderModel = D3D_SHADER_MODEL_6_5;

        EXPECT_EQ(ListMissingFeatures(features), std::vector<std::string>{"Shader Model 6.6"});
    }

    TEST(DeviceFeatures, NamesEverythingForUnknownCard)
    {
        EXPECT_EQ(ListMissingFeatures(DeviceFeatures{}).size(), 3u);
    }

    TEST(DeviceFeatures, DescribesNumbersLikeMicrosoft)
    {
        const DeviceFeatures features{
            .featureLevel = D3D_FEATURE_LEVEL_12_1,
            .shaderModel = D3D_SHADER_MODEL_6_7,
            .bindingTier = D3D12_RESOURCE_BINDING_TIER_3,
        };

        EXPECT_EQ(DescribeFeatures(features), "feature level 12_1, Shader Model 6.7, resource binding tier 3");
    }
}
