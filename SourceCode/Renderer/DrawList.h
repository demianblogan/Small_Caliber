#pragma once

#include "Renderer/ModelData.h"
#include "Renderer/Scene.h"
#include "Renderer/ShaderConstants.h"

#include <glm/mat4x4.hpp>

#include <cstddef>
#include <cstdint>
#include <span>
#include <unordered_map>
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

    // Where the nodes of all objects were in a frame.
    struct NodePlaces
    {
        struct Object
        {
            std::uint32_t model = 0;
            std::size_t firstTransform = 0;
        };

        std::vector<glm::mat4> transforms;
        std::unordered_map<std::uint32_t, Object> objects; // Found by SceneObject::id
    };

    // Everything that has to be drawn in a frame. Equal meshes are together, whichever object they belong to: a hundred
    // links of tracks or trees cost the processor as much as one.
    struct DrawList
    {
        std::vector<InstanceData> instances;
        std::vector<DrawBatch> batches;

        // Kept from one frame to the next, to find out how far everything has moved.
        NodePlaces places;
        NodePlaces previousPlaces;
    };

    // The nodes of every model are found by ModelHandle::index. The old content of the list is replaced, but it must be the
    // one of the previous frame. The matrix is the one of the camera in that frame.
    void BuildDrawList(const Scene& scene, std::span<const std::vector<ModelNode>> nodesOfModels,
                       const glm::mat4& previousViewProjection, DrawList& drawList);
}
