#include "Renderer/DrawList.h"

#include "Core/Profiling/Profiler.h"

#include <algorithm>
#include <cassert>
#include <cstddef>
#include <numeric>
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

        // Finds objects in the last frame. They almost always come in the same order again, so the search goes on where the
        // last one has ended and usually finds the object at once.
        class PreviousObjects
        {
        public:
            explicit PreviousObjects(const std::vector<NodePlaces::Object>& objects)
                : m_objects(objects)
            {}

            // Where the transforms of the object started. Empty if the object is new.
            std::optional<std::size_t> FindFirstTransform(const SceneObject& object)
            {
                if (!object.id.has_value())
                    return std::nullopt;

                const auto isSame = [&](const NodePlaces::Object& previous) { return previous.id == object.id; };
                const auto start = m_objects.begin() + static_cast<std::ptrdiff_t>(m_next);
                auto found = std::find_if(start, m_objects.end(), isSame);
                if (found == m_objects.end())
                {
                    found = std::find_if(m_objects.begin(), start, isSame);
                    if (found == start)
                        return std::nullopt;
                }
                m_next = static_cast<std::size_t>(found - m_objects.begin()) + 1;

                return found->model == object.model.index ? std::optional(found->firstTransform) : std::nullopt;
            }

        private:
            const std::vector<NodePlaces::Object>& m_objects;
            std::size_t m_next = 0;
        };

        // The numbers of the objects, those of the same model next to each other and otherwise in their old order.
        struct SortedObjects
        {
            std::vector<std::size_t> numbers;
            std::vector<std::size_t> firstPlaces; // One for every model, and the end of the last one
        };

        SortedObjects SortByModel(std::span<const SceneObject> objects, std::size_t modelCount)
        {
            SortedObjects sorted{
                .numbers = std::vector<std::size_t>(objects.size()),
                .firstPlaces = std::vector<std::size_t>(modelCount + 1, 0),
            };
            for (const SceneObject& object : objects)
            {
                assert(object.model.index < modelCount);
                ++sorted.firstPlaces[object.model.index + 1];
            }
            std::partial_sum(sorted.firstPlaces.begin(), sorted.firstPlaces.end(), sorted.firstPlaces.begin());

            std::vector<std::size_t> nextPlaces = sorted.firstPlaces;
            for (std::size_t number = 0; number < objects.size(); ++number)
                sorted.numbers[nextPlaces[objects[number].model.index]++] = number;

            return sorted;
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
        BoundingSphere AddWind(BoundingSphere sphere, float windBend, float leafShift, float blastBend)
        {
            const float height = std::max(sphere.middle.y + sphere.radius, 0.0f);
            sphere.radius +=
                (windBend + blastBend * 2.0f) * height * height + leafShift * 3.5f; // The most that MeshShape.hlsli can add up

            return sphere;
        }

        std::size_t CountShownMarks(const SceneObject& object)
        {
            return std::min(object.firstHitMark + object.hitMarkCount, MaxHitMarkCount) -
                   std::min(object.firstHitMark, MaxHitMarkCount);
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
        const SortedObjects sortedObjects = SortByModel(scene.objects, models.size());
        std::vector<NodePlaces::Object>& places = drawList.places.objects;
        std::vector<std::optional<std::size_t>> previousPlaces; // Of the first transform of every object
        PreviousObjects previousObjects(drawList.previousPlaces.objects);
        for (const SceneObject& object : scene.objects)
        {
            places.push_back(NodePlaces::Object{.id = object.id, .model = object.model.index});
            previousPlaces.push_back(previousObjects.FindFirstTransform(object));
        }

        std::vector<glm::mat4>& transforms = drawList.places.transforms;
        for (std::size_t model = 0; model < models.size(); ++model)
        {
            const std::vector<ModelNode>& nodes = models[model].nodes;

            const std::span numbers = std::span(sortedObjects.numbers)
                                          .subspan(sortedObjects.firstPlaces[model],
                                                   sortedObjects.firstPlaces[model + 1] - sortedObjects.firstPlaces[model]);

            // Also for what nobody sees: in the next frame it can come into the picture.
            for (const std::size_t number : numbers)
            {
                places[number].firstTransform = transforms.size();
                AppendWorldTransforms(scene, scene.objects[number], nodes, transforms);
            }

            for (std::size_t mesh = 0; mesh < models[model].meshes.size(); ++mesh)
            {
                const ModelParts::MeshPart& part = models[model].meshes[mesh];
                sorted.Clear();
                for (const std::size_t number : numbers)
                {
                    const SceneObject& object = scene.objects[number];
                    for (const std::size_t node : part.nodes)
                    {
                        const glm::mat4& world = transforms[places[number].firstTransform + node];
                        const float leafShift = node >= object.firstLeafNode ? object.leafShift : 0.0f;
                        const BoundingSphere sphere =
                            AddWind(TransformSphere(part.sphere, world), object.windBend, leafShift, object.blastBend);
                        const bool isSeenByCamera = cameraSpace.Contains(sphere);
                        const bool isSeenBySun = object.isThrowingShadow && sunSpace.has_value() &&
                                                 sunSpace->Contains(sphere) &&
                                                 cameraSpace.ContainsShadow(sphere, views.directionToSun);
                        if (!isSeenByCamera && !isSeenBySun)
                            continue;
                        if (isSeenBySun)
                            drawList.shadowSpheres.push_back(sphere);

                        const glm::mat4& previousWorld =
                            previousPlaces[number].has_value()
                                ? drawList.previousPlaces.transforms[*previousPlaces[number] + node]
                                : world;
                        const InstanceData instance{
                            .world = world,
                            .paintColor = object.paintColor,
                            .windBend = object.windBend,
                            .previousPicture = previousCamera * previousWorld,
                            .opacity = node >= object.firstTransparentNode ? object.opacity : 1.0f,
                            .windShare = object.windShare,
                            .leafShift = leafShift,
                            .blastBend = object.blastBend,
                            .burn = object.burn,
                            .firstHitMark = static_cast<std::uint32_t>(object.firstHitMark),
                            .hitMarkCount = static_cast<std::uint32_t>(CountShownMarks(object)),
                            .node = static_cast<std::uint32_t>(node),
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
