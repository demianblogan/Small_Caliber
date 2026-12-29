#include "Gameplay/LevelBuilding.h"

#include "Gameplay/Groves.h"
#include "Gameplay/ModelLoading.h"
#include "Gameplay/Plants.h"
#include "Platform/ExecutableDirectory.h"
#include "Renderer/GroundData.h"
#include "Renderer/ModelData.h"
#include "World/Components.h"

#include <glm/common.hpp>
#include <glm/geometric.hpp>
#include <glm/trigonometric.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <utility>

namespace SmallCaliber::Gameplay
{
    namespace
    {
        // Red, green, blue and the amount of paint, as in the color texture of a model.
        using Color = std::array<std::uint8_t, 4>;

        // The ground map is larger than the level by this on every side, in meters. The player sees much less of it, but a
        // view of the whole level shows about so much.
        constexpr float MapMargin = 24.0f;

        // A road or a stream that ends behind the border goes straight on over the edge of the map, so its end is never seen.
        std::vector<glm::vec2> ExtendOverEdge(std::span<const glm::vec2> points, const World::LevelSize& size)
        {
            constexpr float Extension = MapMargin * 1.5f;

            const auto extend = [&size](glm::vec2 end, glm::vec2 before) -> std::optional<glm::vec2>
            {
                if (std::abs(end.x) < size.width * 0.5f && std::abs(end.y) < size.depth * 0.5f)
                    return std::nullopt;

                return end + glm::normalize(end - before) * Extension;
            };

            std::vector<glm::vec2> extended(points.begin(), points.end());
            if (const auto first = extend(points.front(), points[1]); first.has_value())
                extended.insert(extended.begin(), *first);
            if (const auto last = extend(points.back(), points[points.size() - 2]); last.has_value())
                extended.push_back(*last);

            return extended;
        }

        bool IsRock(PropKind kind)
        {
            return kind == PropKind::Boulder || kind == PropKind::FlatBoulder;
        }

        // Where the banks of a stream have to stay free.
        std::vector<glm::vec2> FindCrossings(const Level& level, const Stream& stream)
        {
            std::vector<glm::vec2> crossings = stream.fords;
            for (const PropPlace& prop : level.props)
                if (prop.kind == PropKind::WoodenBridge)
                    crossings.emplace_back(prop.x, prop.z);

            return crossings;
        }

        // Small ones at the edge of the water, in no order.
        void AddEdgeStones(const Level& level, const Stream& stream, std::vector<PropPlace>& props)
        {
            struct EdgeStone
            {
                float side = 0.0f;     // The bank
                float distance = 0.0f; // From the edge of the water, away from the middle
                float scale = 1.0f;
            };

            constexpr std::array Stones{EdgeStone{-1.0f, 0.0f, 0.17f},   EdgeStone{1.0f, 0.20f, 0.11f},
                                        EdgeStone{1.0f, -0.15f, 0.22f},  EdgeStone{-1.0f, 0.35f, 0.12f},
                                        EdgeStone{-1.0f, -0.20f, 0.13f}, EdgeStone{1.0f, 0.40f, 0.16f},
                                        EdgeStone{1.0f, -0.05f, 0.13f}};
            constexpr std::size_t CurveStep = 2;
            constexpr float FreeReach = 3.6f;

            const std::vector<glm::vec2> crossings = FindCrossings(level, stream);
            const std::vector<glm::vec2> curve = World::CreateCurve(ExtendOverEdge(stream.points, CalculateLevelSize(level)));
            for (std::size_t index = 0; index + CurveStep < curve.size(); index += CurveStep)
            {
                if (std::ranges::any_of(crossings,
                                        [&](glm::vec2 crossing) { return glm::distance(curve[index], crossing) < FreeReach; }))
                    continue;

                const glm::vec2 direction = glm::normalize(curve[index + 1] - curve[index]);
                const EdgeStone& stone = Stones[index / CurveStep % Stones.size()];
                const glm::vec2 place = curve[index] + glm::vec2(-direction.y, direction.x) *
                                                           (stone.side * (stream.width * 0.5f + stone.distance));
                props.push_back(
                    PropPlace{PropKind::Boulder, place.x, place.y, static_cast<float>(index) * 47.0f, stone.scale});
            }
        }

        // The water flows around the part of a rock that comes out of it.
        void AddWaterStones(std::span<const PropPlace> props, World::GroundMap& map)
        {
            // Of the ordinary size. In deep water only the narrower tops are seen.
            constexpr float RockRadius = 1.43f;
            constexpr float DeepRockRadius = 1.15f;
            constexpr float DeepWater = 0.6f;
            for (const PropPlace& prop : props)
                if (IsRock(prop.kind))
                {
                    const glm::vec2 place(prop.x, prop.z);
                    const bool isDeep = map.ReadWaterDepth(place) > DeepWater;
                    map.AddWaterStone(place, (isDeep ? DeepRockRadius : RockRadius) * prop.scale);
                }
        }

        Renderer::TextureData CreatePixel(const Color& color, Renderer::ColorSpace colorSpace)
        {
            const auto bytes = std::as_bytes(std::span(color));

            return Renderer::CreateTextureData(
                Renderer::ImageData{.width = 1, .height = 1, .pixels = std::vector(bytes.begin(), bytes.end())}, colorSpace);
        }

        // A cube that is painted everywhere, flat and dull.
        Renderer::ModelData CreateBlockModel()
        {
            Renderer::ModelData model;
            model.nodes.push_back(Renderer::ModelNode{.name = "Root", .parent = std::nullopt, .mesh = 0});
            model.meshes.push_back(Renderer::CreateCube(1.0f));
            model.colorTexture = CreatePixel({0, 0, 0, 255}, Renderer::ColorSpace::sRGB);
            // Open to the sky, rough, not metal
            model.surfaceTexture = CreatePixel({255, 235, 0, 255}, Renderer::ColorSpace::Linear);
            // Straight out of the surface
            model.normalTexture = CreatePixel({128, 128, 255, 255}, Renderer::ColorSpace::Linear);

            return model;
        }

        std::expected<void, std::string> AddBlocks(std::span<const Block> blocks, entt::registry& registry,
                                                   Physics::PhysicsWorld& physics, Renderer::RenderSystem& renderSystem)
        {
            if (blocks.empty())
                return {};

            const std::expected<Renderer::ModelHandle, std::string> model = renderSystem.AddModel(CreateBlockModel(), "Block");
            if (!model.has_value())
                return std::unexpected(model.error());

            for (const Block& block : blocks)
            {
                const World::Placement placement{
                    .position = glm::vec3(block.x, block.size.y * 0.5f, block.z),
                    .heading = glm::radians(block.headingInDegrees),
                    .scale = block.size,
                };
                const entt::entity thing = registry.create();
                registry.emplace<World::Placement>(thing, placement);
                registry.emplace<World::Appearance>(thing, World::Appearance{.model = *model, .paintColor = block.color});
                physics.AddObstacle(Physics::Box{.position = placement.position,
                                                 .size = glm::vec2(placement.scale.x, placement.scale.z),
                                                 .heading = placement.heading});
            }

            return {};
        }
    }

    World::LevelSize CalculateLevelSize(const Level& level)
    {
        glm::vec2 reach(0.0f);
        for (const BorderCorner& corner : level.border)
            reach = glm::max(reach, glm::abs(corner.place));

        return World::LevelSize{.width = reach.x * 2.0f, .depth = reach.y * 2.0f};
    }

    std::vector<PropPlace> CollectProps(const Level& level)
    {
        std::vector<PropPlace> props = level.props;
        for (const FenceRow& fence : level.fences)
            AddFence(fence, props);
        for (const Stream& stream : level.streams)
            if (stream.hasEdgeStones)
                AddEdgeStones(level, stream, props);

        return props;
    }

    World::GroundMap CreateGroundMap(const Level& level, std::span<const PropPlace> props)
    {
        const World::LevelSize size = CalculateLevelSize(level);
        World::GroundMap map(glm::vec2(size.width, size.depth) + MapMargin * 2.0f);

        for (const GroundPatch& patch : level.patches)
        {
            // The map counts angles from X to Z, which is clockwise from above.
            const float heading = -glm::radians(patch.headingInDegrees);
            switch (patch.kind)
            {
                case PatchKind::Dirt:
                    map.PaintDirt(patch.place, patch.radii, heading);
                    break;
                case PatchKind::Sand:
                    map.PaintSand(patch.place, patch.radii, heading);
                    break;
            }
        }
        for (const Road& road : level.roads)
            map.PaintRoad(ExtendOverEdge(road.points, size), road.width, road.hasGrassStrip);
        for (const Stream& stream : level.streams)
            switch (stream.kind)
            {
                case StreamKind::Brook:
                    map.DigBrook(ExtendOverEdge(stream.points, size), stream.width, stream.fords);
                    break;
                case StreamKind::River:
                    map.DigRiver(ExtendOverEdge(stream.points, size), stream.width);
                    break;
            }
        for (const PropPlace& prop : props)
            if (prop.kind == PropKind::WoodenBridge)
                AddBridge(prop, map);
        AddWaterStones(props, map);

        return map;
    }

    std::expected<World::GroundMap, std::string> BuildLevel(const Level& level, entt::registry& registry,
                                                            Physics::PhysicsWorld& physics,
                                                            Renderer::RenderSystem& renderSystem)
    {
        std::expected<Renderer::GroundData, std::string> ground =
            Renderer::LoadGround(Platform::GetExecutableDirectory() / "Assets" / "Textures");
        if (!ground.has_value())
            return std::unexpected(ground.error());

        std::vector<PropPlace> propPlaces = CollectProps(level);
        World::GroundMap map = CreateGroundMap(level, propPlaces);

        // The groves need to know where roads and water are, and never change the ground themselves.
        const GroveContents groves = GrowGroves(level, propPlaces, map);
        propPlaces.append_range(groves.props);
        std::vector<PlantPlace> plantPlaces = level.plants;
        plantPlaces.append_range(groves.plants);

        ground->map = Renderer::CreateTextureData(map.GetImage(), Renderer::ColorSpace::Linear);
        ground->mapSize = map.GetSize();
        ground->streams = map.GetStreams();
        if (const auto set = renderSystem.SetGround(*ground); !set.has_value())
            return std::unexpected(set.error());

        if (const auto added = AddBlocks(level.blocks, registry, physics, renderSystem); !added.has_value())
            return std::unexpected(added.error());

        for (const std::vector<glm::vec2>& outline : map.CreateDeepWaterOutlines())
            physics.AddOutline(outline);
        std::vector<glm::vec2> border;
        for (const BorderCorner& corner : level.border)
            border.push_back(corner.place);
        physics.AddBorder(border);

        if (!plantPlaces.empty())
        {
            const std::expected<PlantModels, std::string> plants = LoadModels(renderSystem, PlantNames);
            if (!plants.has_value())
                return std::unexpected(plants.error());

            AddPlants(registry, physics, *plants, plantPlaces);
        }

        if (!propPlaces.empty())
        {
            const std::expected<PropModels, std::string> props = LoadProps(renderSystem);
            if (!props.has_value())
                return std::unexpected(props.error());

            AddProps(registry, physics, *props, propPlaces, map);
        }

        return map;
    }
}
