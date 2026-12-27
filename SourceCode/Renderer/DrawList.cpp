#include "Renderer/DrawList.h"

#include "Core/Profiling/Profiler.h"

#include <algorithm>
#include <cassert>
#include <cstddef>
#include <optional>
#include <utility>

namespace SmallCaliber::Renderer
{
    namespace
    {
        // Appends the matrices that take the points of every node to their places in the world.
        void AppendWorldTransforms(const Scene& scene, const SceneObject& object, std::span<const ModelNode> nodes,
                                   std::vector<glm::mat4>& transforms)
        {
            assert(!object.firstNodeTransform.has_value() ||
                   *object.firstNodeTransform + nodes.size() <= scene.nodeTransforms.size());

            const std::size_t first = transforms.size();
            for (std::size_t index = 0; index < nodes.size(); ++index)
            {
                const ModelNode& node = nodes[index];
                const glm::mat4& transform = object.firstNodeTransform.has_value()
                                                 ? scene.nodeTransforms[*object.firstNodeTransform + index]
                                                 : node.transform;

                // A parent stands before its children, so its own matrix is ready when they need it.
                transforms.push_back((node.parent.has_value() ? transforms[first + *node.parent] : object.transform) *
                                     transform);
            }
        }

        // The place in the list of the previous transforms where the ones of the object start. Empty if the object is new.
        std::optional<std::size_t> FindPreviousPlace(const NodePlaces& previousPlaces, const SceneObject& object)
        {
            if (!object.id.has_value())
                return std::nullopt;

            const auto found = previousPlaces.objects.find(*object.id);
            if (found == previousPlaces.objects.end() || found->second.model != object.model.index)
                return std::nullopt;

            return found->second.firstTransform;
        }

        std::size_t CountMeshes(std::span<const ModelNode> nodes)
        {
            std::size_t count = 0;
            for (const ModelNode& node : nodes)
                if (node.mesh.has_value())
                    count = std::max(count, *node.mesh + 1);

            return count;
        }
    }

    void BuildDrawList(const Scene& scene, std::span<const std::vector<ModelNode>> nodesOfModels,
                       const glm::mat4& previousViewProjection, DrawList& drawList)
    {
        PROFILE_ZONE("Build draw list");

        drawList.instances.clear();
        drawList.batches.clear();

        std::swap(drawList.places, drawList.previousPlaces);
        drawList.places.transforms.clear();
        drawList.places.objects.clear();

        std::vector<const SceneObject*> objects;
        std::vector<std::optional<std::size_t>> previousPlaces;
        std::vector<glm::mat4>& transforms = drawList.places.transforms;
        for (std::size_t model = 0; model < nodesOfModels.size(); ++model)
        {
            const std::vector<ModelNode>& nodes = nodesOfModels[model];

            objects.clear();
            previousPlaces.clear();
            const std::size_t firstTransform = transforms.size();
            for (const SceneObject& object : scene.objects)
            {
                assert(object.model.index < nodesOfModels.size());
                if (object.model.index == model)
                    objects.push_back(&object);
            }

            // The shadow map draws only the first ones.
            std::ranges::stable_partition(objects, &SceneObject::isThrowingShadow);
            const auto throwingCount =
                static_cast<std::size_t>(std::ranges::count(objects, true, &SceneObject::isThrowingShadow));

            for (const SceneObject* object : objects)
            {
                if (object->id.has_value())
                    drawList.places.objects[*object->id] =
                        NodePlaces::Object{.model = object->model.index, .firstTransform = transforms.size()};
                previousPlaces.push_back(FindPreviousPlace(drawList.previousPlaces, *object));
                AppendWorldTransforms(scene, *object, nodes, transforms);
            }

            for (std::size_t mesh = 0; mesh < CountMeshes(nodes); ++mesh)
            {
                const std::size_t firstInstance = drawList.instances.size();
                std::size_t shadowInstanceCount = 0;
                for (std::size_t object = 0; object < objects.size(); ++object)
                {
                    for (std::size_t node = 0; node < nodes.size(); ++node)
                    {
                        if (nodes[node].mesh != mesh)
                            continue;

                        const glm::mat4& world = transforms[firstTransform + object * nodes.size() + node];
                        const glm::mat4& previousWorld =
                            previousPlaces[object].has_value()
                                ? drawList.previousPlaces.transforms[*previousPlaces[object] + node]
                                : world;
                        drawList.instances.push_back(InstanceData{
                            .world = world,
                            .paintColor = objects[object]->paintColor,
                            .previousPicture = previousViewProjection * previousWorld,
                        });
                    }

                    if (object < throwingCount)
                        shadowInstanceCount = drawList.instances.size() - firstInstance;
                }

                const std::size_t instanceCount = drawList.instances.size() - firstInstance;
                if (instanceCount > 0)
                    drawList.batches.push_back(DrawBatch{
                        .model = static_cast<std::uint32_t>(model),
                        .mesh = static_cast<std::uint32_t>(mesh),
                        .firstInstance = static_cast<std::uint32_t>(firstInstance),
                        .instanceCount = static_cast<std::uint32_t>(instanceCount),
                        .shadowInstanceCount = static_cast<std::uint32_t>(shadowInstanceCount),
                    });
            }
        }
    }
}
