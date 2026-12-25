#include "Renderer/DeviceFeatures.h"

#include <directx/d3dx12_check_feature_support.h>

#include <format>
#include <utility>

namespace SmallCaliber::Renderer
{
    namespace
    {
        // The enums of Direct3D keep the numbers in hexadecimal digits: 0xc100 is 12_1 and 0x67 is 6.7.
        std::string DescribeFeatureLevel(D3D_FEATURE_LEVEL level)
        {
            const int value = std::to_underlying(level);

            return std::format("feature level {}_{}", value >> 12, (value >> 8) & 0xF);
        }

        std::string DescribeShaderModel(D3D_SHADER_MODEL model)
        {
            const int value = std::to_underlying(model);

            return std::format("Shader Model {}.{}", value >> 4, value & 0xF);
        }

        std::string DescribeBindingTier(D3D12_RESOURCE_BINDING_TIER tier)
        {
            return std::format("resource binding tier {}", std::to_underlying(tier));
        }
    }

    DeviceFeatures ReadDeviceFeatures(ID3D12Device* device)
    {
        // A helper of the DirectX headers. It asks the driver about everything at once; what the driver does not know
        // gets the lowest value.
        CD3DX12FeatureSupport support;
        if (FAILED(support.Init(device)))
            return DeviceFeatures{};

        return DeviceFeatures{
            .featureLevel = support.MaxSupportedFeatureLevel(),
            .shaderModel = support.HighestShaderModel(),
            .bindingTier = support.ResourceBindingTier(),
        };
    }

    std::vector<std::string> ListMissingFeatures(const DeviceFeatures& features)
    {
        std::vector<std::string> missing;
        if (features.featureLevel < RequiredFeatures.featureLevel)
            missing.push_back(DescribeFeatureLevel(RequiredFeatures.featureLevel));
        if (features.shaderModel < RequiredFeatures.shaderModel)
            missing.push_back(DescribeShaderModel(RequiredFeatures.shaderModel));
        if (features.bindingTier < RequiredFeatures.bindingTier)
            missing.push_back(DescribeBindingTier(RequiredFeatures.bindingTier));

        return missing;
    }

    std::string DescribeFeatures(const DeviceFeatures& features)
    {
        return std::format("{}, {}, {}", DescribeFeatureLevel(features.featureLevel),
                           DescribeShaderModel(features.shaderModel), DescribeBindingTier(features.bindingTier));
    }
}
