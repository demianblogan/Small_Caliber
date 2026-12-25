#pragma once

#include <directx/d3d12.h>

#include <string>
#include <vector>

namespace SmallCaliber::Renderer
{
    // The abilities of a video card that the game depends on.
    struct DeviceFeatures
    {
        // A set of abilities with one number, such as 12_1.
        D3D_FEATURE_LEVEL featureLevel{};

        // The version of the shader language that the driver understands.
        D3D_SHADER_MODEL shaderModel{};

        // How many resources shaders can reach at once. Tier 3 has no limit but the size of the descriptor heap.
        D3D12_RESOURCE_BINDING_TIER bindingTier{};
    };

    // What every video card must have to run the game. Shader Model 6.6 lets shaders take any resource by its index in
    // the descriptor heap, which the whole renderer is built on.
    inline constexpr DeviceFeatures RequiredFeatures{
        .featureLevel = D3D_FEATURE_LEVEL_12_0,
        .shaderModel = D3D_SHADER_MODEL_6_6,
        .bindingTier = D3D12_RESOURCE_BINDING_TIER_3,
    };

    [[nodiscard]] DeviceFeatures ReadDeviceFeatures(ID3D12Device* device);

    // One line for each thing that is missing, empty if the game can run.
    [[nodiscard]] std::vector<std::string> ListMissingFeatures(const DeviceFeatures& features);

    // "feature level 12_1, Shader Model 6.7, resource binding tier 3"
    [[nodiscard]] std::string DescribeFeatures(const DeviceFeatures& features);
}
