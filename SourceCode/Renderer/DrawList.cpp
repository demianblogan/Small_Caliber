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

        // The copies of one mesh, sorted by who sees them. In this order the ones of the sun and the ones of the camera are
        // both in one piece.
        struct SortedInstances
        {
            std::vector<InstanceData> onlySun;
            std::vector<InstanceData> both;
            std::vector<InstanceData> onlyCamera;
            std::vector<InstanceData> transparent; // Those that the sun sees are in its list as well

            void Clear()
            {
                onlySun.clear();
                both.clear();
                onlyCamera.clear();
                transparent.clear();
            }

            void Add(const InstanceData& instance, bool isSeenByCamera, bool isSeenBySun)
            {
                const bool isTransparent = instance.opacity < 1.0f;
                if (isSeenByCamera && isTransparent)
                    transparent.push_back(instance);

                if (isSeenByCamera && !isTransparent)
                    (isSeenBySun ? both : onlyCamera).push_back(instance);
                else if (isSeenBySun)
                    onlySun.push_back(instance);
            }
        };

        // The wind moves the top of a plant out of its ball.
        BoundingSphere AddWind(BoundingSphere sphere, float windBend)
        {
            const float height = std::max(sphere.middle.y + sphere.radius, 0.0f);
            sphere.radius += windBend * height * height;

            return sphere;
        }

        // Appends the copies to the list and tells where they are.
        DrawBatch AppendInstances(const SortedInstances& sorted, std::vector<InstanceData>& instances)
        {
            const std::size_t first = instances.size();
            instances.insert(instances.end(), sorted.onlySun.begin(), sorted.onlySun.end());
            instances.insert(instances.end(), sorted.both.begin(), sorted.both.end());
            instances.insert(instances.end(), sorted.onlyCamera.begin(), sorted.onlyCamera.end());
            const std::size_t firstTransparent = instances.size();
            instances.insert(instances.end(), sorted.transparent.begin(), sorted.transparent.end());

            return DrawBatch{
                .seenByCamera = {.first = static_cast<std::uint32_t>(first + sorted.onlySun.size()),
                                 .count = static_cast<std::uint32_t>(sorted.both.size() + sorted.onlyCamera.size())},
                .seenBySun = {.first = static_cast<std::uint32_t>(first),
                              .count = static_cast<std::uint32_t>(sorted.onlySun.size() + sorted.both.size())},
                .transparent = {.first = static_cast<std::uint32_t>(firstTransparent),
                                .count = static_cast<std::uint32_t>(sorted.transparent.size())},
            };
        }
    }

    ModelParts CollectModelParts(const ModelData& model)
    {
        ModelParts parts{.nodes = model.nodes};
        parts.meshes.reserve(model.meshes.size());
        for (const MeshData& mesh : model.meshes)
            parts.meshes.push_back(ModelParts::MeshPart{.sphere = CalculateBoundingSphere(mesh.vertices)});

        for (std::size_t node = 0; node < model.nodes.size(); ++node)
            if (const std::optional<std::size_t> mesh = model.nodes[node].mesh; mesh.has_value())
                parts.meshes[*mesh].nodes.push_back(node);

        return parts;
    }

    void BuildDrawList(const Scene& scene, std::span<const ModelParts> models, const DrawListViews& views, DrawList& drawList)
    {
        PROFILE_ZONE("Build draw list");

        drawList.instances.clear();
        drawList.batches.clear();
        drawList.shadowSpheres.clear();

        std::swap(drawList.places, drawList.previousPlaces);
        drawList.places.transforms.clear();
        drawList.places.objects.clear();

        const VisibleSpace cameraSpace(views.camera);
        const std::optional<VisibleSpace> sunSpace =
            views.sun.has_value() ? std::optional<VisibleSpace>(*views.sun) : std::nullopt;

        const glm::mat4 previousCamera = drawList.previousCamera.value_or(views.camera);
        drawList.previousCamera = views.camera;

        SortedInstances sorted;
        std::vector<const SceneObject*> objects;
        std::vector<std::optional<std::size_t>> previousPlaces;
        std::vector<glm::mat4>& transforms = drawList.places.transforms;
        for (std::size_t model = 0; model < models.size(); ++model)
        {
            const std::vector<ModelNode>& nodes = models[model].nodes;

            objects.clear();
            previousPlaces.clear();
            const std::size_t firstTransform = transforms.size();
            for (const SceneObject& object : scene.objects)
            {
                assert(object.model.index < models.size());
                if (object.model.index != model)
                    continue;

                // Also for what nobody sees: in the next frame it can come into the picture.
                objects.push_back(&object);
                if (object.id.has_value())
                    drawList.places.objects[*object.id] =
                        NodePlaces::Object{.model = object.model.index, .firstTransform = transforms.size()};
                previousPlaces.push_back(FindPreviousPlace(drawList.previousPlaces, object));
                AppendWorldTransforms(scene, object, nodes, transforms);
            }

            for (std::size_t mesh = 0; mesh < models[model].meshes.size(); ++mesh)
            {
                const ModelParts::MeshPart& part = models[model].meshes[mesh];
                sorted.Clear();
                for (std::size_t object = 0; object < objects.size(); ++object)
                {
                    for (const std::size_t node : part.nodes)
                    {
                        const glm::mat4& world = transforms[firstTransform + object * nodes.size() + node];
                        const BoundingSphere sphere = AddWind(TransformSphere(part.sphere, world), objects[object]->windBend);
                        const bool isSeenBySun =
                            objects[object]->isThrowingShadow && sunSpace.has_value() && sunSpace->Contains(sphere);
                        const bool isSeenByCamera = cameraSpace.Contains(sphere);
                        if (!isSeenByCamera && !isSeenBySun)
                            continue;
                        if (isSeenBySun)
                            drawList.shadowSpheres.push_back(sphere);

                        const glm::mat4& previousWorld =
                            previousPlaces[object].has_value()
                                ? drawList.previousPlaces.transforms[*previousPlaces[object] + node]
                                : world;
                        const InstanceData instance{
                            .world = world,
                            .paintColor = objects[object]->paintColor,
                            .windBend = objects[object]->windBend,
                            .previousPicture = previousCamera * previousWorld,
                            .opacity = node >= objects[object]->firstTransparentNode ? objects[object]->opacity : 1.0f,
                            .windShare = objects[object]->windShare,
                        };
                        sorted.Add(instance, isSeenByCamera, isSeenBySun);
                    }
                }

                DrawBatch batch = AppendInstances(sorted, drawList.instances);
                batch.model = static_cast<std::uint32_t>(model);
                batch.mesh = static_cast<std::uint32_t>(mesh);
                if (batch.seenByCamera.count > 0 || batch.seenBySun.count > 0 || batch.transparent.count > 0)
                    drawList.batches.push_back(batch);
            }
        }
    }
}
