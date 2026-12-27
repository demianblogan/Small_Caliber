#include "Renderer/TextureTransitions.h"

#include <algorithm>
#include <cassert>
#include <utility>

namespace SmallCaliber::Renderer
{
    D3D12_RESOURCE_STATES GetResourceState(TextureUsage usage)
    {
        switch (usage)
        {
            case TextureUsage::ColorTarget:
                return D3D12_RESOURCE_STATE_RENDER_TARGET;
            case TextureUsage::DepthTarget:
                return D3D12_RESOURCE_STATE_DEPTH_WRITE;
            case TextureUsage::ShaderInput:
                return D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE;
            case TextureUsage::ComputeInput:
                return D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE;
            case TextureUsage::ComputeOutput:
                return D3D12_RESOURCE_STATE_UNORDERED_ACCESS;
            case TextureUsage::Presenting:
                return D3D12_RESOURCE_STATE_PRESENT;
        }

        std::unreachable();
    }

    std::vector<TextureTransition> PlanTransitions(std::span<const TextureAccess> accesses, std::span<TextureUsage> usages)
    {
        std::vector<TextureTransition> transitions;
        for (const TextureAccess& access : accesses)
        {
            assert(access.texture < usages.size());

            TextureUsage& usage = usages[access.texture];
            if (usage == access.usage)
                continue;

            // A second change in the same step would mean that the step uses the texture in two ways.
            assert(!std::ranges::contains(transitions, access.texture, &TextureTransition::texture));

            transitions.push_back(TextureTransition{.texture = access.texture, .before = usage, .after = access.usage});
            usage = access.usage;
        }

        return transitions;
    }
}
