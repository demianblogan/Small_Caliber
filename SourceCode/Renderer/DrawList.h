#pragma once

#include "Renderer/ModelData.h"
#include "Renderer/Scene.h"
#include "Renderer/ShaderConstants.h"
#include "Renderer/Visibility.h"

#include <glm/mat4x4.hpp>
#include <glm/vec3.hpp>

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

namespace SmallCaliber::Renderer
{
    // Copies of a mesh that stand next to each other in DrawList::instances.
    struct InstanceRange
    {
        std::uint32_t first = 0;
        std::uint32_t count = 0;
    };

    // One order to the video card: draw a mesh several times at once. The camera and the sun see different copies; those that
    // both of them see belong to both ranges.
    struct DrawBatch
    {
        std::uint32_t model = 0;
        std::uint32_t mesh = 0;
        InstanceRange seenByCamera;
        InstanceRange seenBySun;   // Only those that throw a shadow
        InstanceRange transparent; // Seen by the camera, but not in the first range: they are drawn after everything else
    };

    // What the draw list has to know about a model.
    struct ModelParts
    {
        struct MeshPart
        {
            BoundingSphere sphere;
            std::vector<std::size_t> nodes; // All nodes that show the mesh
        };

        std::vector<ModelNode> nodes;
        std::vector<MeshPart> meshes;
    };

    [[nodiscard]] ModelParts CollectModelParts(const ModelData& model);

    // The matrices take a point of the world to its place in a picture.
    struct DrawListViews
    {
        glm::mat4 camera{1.0f};
        std::optional<glm::mat4> sun; // Empty if there are no shadows
        glm::vec3 directionToSun{0.0f, 1.0f, 0.0f};
    };

    // Where the nodes of all objects were in a frame.
    struct NodePlaces
    {
        struct Object
        {
            std::optional<std::uint32_t> id; // SceneObject::id
            std::uint32_t model = 0;
            std::size_t firstTransform = 0;
        };

        std::vector<glm::mat4> transforms;
        std::vector<Object> objects; // In the order of the scene
    };

    // Everything that has to be drawn in a frame, without what nobody sees. Equal meshes are together, whichever object they
    // belong to: a hundred links of tracks or trees cost the processor as much as one.
    struct DrawList
    {
        std::vector<InstanceData> instances;
        std::vector<DrawBatch> batches;
        std::vector<BoundingSphere> shadowSpheres; // Around every copy that the sun sees

        // Kept from one frame to the next, to find out how far everything has moved.
        NodePlaces places;
        NodePlaces previousPlaces;
        std::optional<glm::mat4> previousCamera; // Empty before the first frame
    };

    // The models are found by ModelHandle::index. The old content of the list is replaced, but it must be the one of the
    // previous frame.
    void BuildDrawList(const Scene& scene, std::span<const ModelParts> models, const DrawListViews& views, DrawList& drawList);
}
