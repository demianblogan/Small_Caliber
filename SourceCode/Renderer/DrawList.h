#pragma once

#include "Renderer/ModelData.h"
#include "Renderer/Scene.h"
#include "Renderer/ShaderConstants.h"

#include <cstdint>
#include <span>
#include <vector>

namespace SmallCaliber::Renderer
{
    // One order to the video card: draw a mesh several times at once. The copies stand next to each other in
    // DrawList::instances.
    struct DrawBatch
    {
        std::uint32_t model = 0;
        std::uint32_t mesh = 0;
        std::uint32_t firstInstance = 0;
        std::uint32_t instanceCount = 0;

        // The copies that throw a shadow come first.
        std::uint32_t shadowInstanceCount = 0;
    };

    // Everything that has to be drawn in a frame. Equal meshes are together, whichever object they belong to: a hundred
    // links of tracks or trees cost the processor as much as one.
    struct DrawList
    {
        std::vector<InstanceData> instances;
        std::vector<DrawBatch> batches;
    };

    // The nodes of every model are found by ModelHandle::index. The old content of the list is replaced.
    void BuildDrawList(const Scene& scene, std::span<const std::vector<ModelNode>> nodesOfModels, DrawList& drawList);
}
