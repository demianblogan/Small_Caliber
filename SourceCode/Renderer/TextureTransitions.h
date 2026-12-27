#pragma once

#include <directx/d3d12.h>

#include <cstdint>
#include <span>
#include <vector>

namespace SmallCaliber::Renderer
{
    // What the video card does with a texture at a moment. The card stores a texture differently for each of these, so it
    // has to be told about every change.
    enum class TextureUsage
    {
        ColorTarget,   // Colors are drawn into it
        DepthTarget,   // The same for depth
        ShaderInput,   // Pixel shaders read it
        ComputeInput,  // Compute shaders read it
        ComputeOutput, // Compute shaders write it
        Presenting,    // Windows shows it on the screen
    };

    // "The texture will be used like this". The number is a place in the list of usages, see PlanTransitions().
    struct TextureAccess
    {
        std::uint32_t texture = 0;
        TextureUsage usage = TextureUsage::ColorTarget;
    };

    struct TextureTransition
    {
        std::uint32_t texture = 0;
        TextureUsage before = TextureUsage::ColorTarget;
        TextureUsage after = TextureUsage::ColorTarget;

        bool operator==(const TextureTransition&) const = default;
    };

    // The name of Direct3D for a usage.
    [[nodiscard]] D3D12_RESOURCE_STATES GetResourceState(TextureUsage usage);

    // Finds the textures that have to change before the next step of the frame. "usages" says how every texture is used now
    // and is brought up to date. One step cannot use the same texture in two ways.
    [[nodiscard]] std::vector<TextureTransition> PlanTransitions(std::span<const TextureAccess> accesses,
                                                                 std::span<TextureUsage> usages);
}
