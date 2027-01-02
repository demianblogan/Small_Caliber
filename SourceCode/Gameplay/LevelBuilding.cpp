#include "Gameplay/LevelBuilding.h"

#include "Gameplay/DrivingObstacle.h"
#include "Gameplay/Groves.h"
#include "Gameplay/LevelItems.h"
#include "Gameplay/ModelLoading.h"
#include "Gameplay/Plants.h"
#include "Gameplay/Solid.h"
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

        // A road or a stream that ends behind the border goes straight on over the edge of the map, so its end is never seen.
        std::vector<glm::vec2> ExtendOverEdge(std::span<const glm::vec2> points, const Level& level)
        {
            const World::LevelSize size = CalculateLevelSize(level);
            const float extension = static_cast<float>(level.landMargin) * 1.5f;
            const auto extend = [&](glm::vec2 end, glm::vec2 before) -> std::optional<glm::vec2>
            {
                if (std::abs(end.x) < size.width * 0.5f && std::abs(end.y) < size.depth * 0.5f)
                    return std::nullopt;

                return end + glm::normalize(end - before) * extension;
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
            const std::vector<glm::vec2> curve = World::CreateCurve(ExtendOverEdge(stream.points, level));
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

        void MarkItem(entt::registry& registry, entt::entity entity, const LevelItem& item, const Renderer::Bounds& bounds)
        {
            registry.emplace<ItemPart>(
                entity, ItemPart{.item = item, .bounds = bounds, .start = registry.get<World::Placement>(entity)});
        }

        // What a block is for a tank.
        FootprintPart CreateFootprint(const Block& block)
        {
            return FootprintPart{.middle = glm::vec2(block.x, block.z),
                                 .size = glm::vec2(block.size.x, block.size.z),
                                 .heading = glm::radians(block.headingInDegrees)};
        }

        void AddBlocks(std::span<const Block> blocks, Renderer::ModelHandle model, entt::registry& registry,
                       Physics::PhysicsWorld& physics)
        {
            constexpr Renderer::Bounds Cube{.lowest = glm::vec3(-0.5f), .highest = glm::vec3(0.5f)};

            for (std::size_t index = 0; index < blocks.size(); ++index)
            {
                const Block& block = blocks[index];
                const World::Placement placement{
                    .position = glm::vec3(block.x, block.size.y * 0.5f, block.z),
                    .heading = glm::radians(block.headingInDegrees),
                    .scale = block.size,
                };
                const entt::entity thing = registry.create();
                registry.emplace<World::Placement>(thing, placement);
                registry.emplace<World::Appearance>(thing, World::Appearance{.model = model, .paintColor = block.color});
                MarkItem(registry, thing, LevelItem{LevelItem::Kind::Block, index}, Cube);
                const Physics::BodyHandle body =
                    physics.AddObstacle(Physics::Box{.position = placement.position,
                                                     .size = glm::vec2(placement.scale.x, placement.scale.z),
                                                     .heading = placement.heading});
                registry.emplace<Solid>(thing, Solid{.material = Material::Stone, .bodies = {body}});
                registry.emplace<DrivingObstacle>(
                    thing, DrivingObstacle{.hindrance = Hindrance::Closed, .shapes = {CreateFootprint(block)}});
            }
        }

        DrivingObstacle CreateDrivingObstacle(const PlantPlace& plant)
        {
            constexpr float DenseShare = 0.6f; // The edge of a bush stops nobody

            const PlantTraits& traits = GetPlantTraits(plant.kind);
            const bool isBush = traits.size == PlantSize::Bush;
            const Hindrance treeHindrance = traits.size == PlantSize::BigTree ? Hindrance::Closed : Hindrance::SmallTree;

            return DrivingObstacle{
                .hindrance = isBush ? Hindrance::Bush : treeHindrance,
                .shapes = {FootprintPart{.middle = glm::vec2(plant.x, plant.z),
                                         .radius =
                                             (isBush ? traits.crownRadius * DenseShare : traits.trunkRadius) * plant.scale}},
            };
        }

        // Without shapes for a thing that is in nobody's way.
        DrivingObstacle CreateDrivingObstacle(const entt::registry& registry, entt::entity prop, const PropPlace& place)
        {
            DrivingObstacle obstacle{.hindrance = Hindrance::Closed, .shapes = PlaceFootprint(place)};
            const Breakable* thing = registry.try_get<const Breakable>(prop);
            if (!obstacle.shapes.empty() || thing == nullptr)
                return obstacle;

            if (const std::optional<Physics::Box> box = FindTarget(*thing, registry.get<World::Placement>(prop));
                box.has_value())
                return DrivingObstacle{.hindrance = Hindrance::Light,
                                       .shapes = {FootprintPart{.middle = glm::vec2(box->position.x, box->position.z),
                                                                .size = box->size,
                                                                .heading = box->heading}}};

            return obstacle;
        }

        // The crown and the trunk together. The corners of a box around the crown would reach far over it.
        Renderer::Bounds CalculatePlantBounds(PlantKind kind)
        {
            constexpr float CrownShare = 0.8f;

            const PlantTraits& traits = GetPlantTraits(kind);
            const float reach = traits.crownRadius * CrownShare;

            return Renderer::Bounds{.lowest = glm::vec3(-reach, 0.0f, -reach),
                                    .highest = glm::vec3(reach, traits.height, reach)};
        }

        glm::vec2 FindLastPost(const FenceRow& fence)
        {
            const float heading = glm::radians(fence.headingInDegrees);
            const float length = static_cast<float>(fence.sectionCount) * FenceSectionLength;

            return glm::vec2(fence.x, fence.z) + glm::vec2(std::cos(heading), -std::sin(heading)) * length;
        }

        // Where two fences meet, one post is enough: two of them would stand in each other, turned to different sides. Every
        // section brings its first post along, so the last one of the other fence is left out.
        bool HasLastPost(const Level& level, std::size_t number)
        {
            constexpr float Reach = 0.05f; // In meters. Places are rounded

            const FenceRow& fence = level.fences[number];
            const glm::vec2 post = FindLastPost(fence);
            for (std::size_t index = 0; index < level.fences.size(); ++index)
            {
                const FenceRow& other = level.fences[index];
                if (index == number || other.section != fence.section)
                    continue;
                if (glm::distance(glm::vec2(other.x, other.z), post) < Reach ||
                    (index < number && glm::distance(FindLastPost(other), post) < Reach))
                    return false;
            }

            return true;
        }

        // Whose thing it is, in the order of CollectProps(). The small stones at the water belong to nobody.
        std::vector<LevelItem> FindOwnersOfProps(const Level& level)
        {
            std::vector<LevelItem> owners;
            for (std::size_t index = 0; index < level.props.size(); ++index)
                owners.push_back(LevelItem{LevelItem::Kind::Prop, index});
            for (std::size_t index = 0; index < level.fences.size(); ++index)
                owners.insert(owners.end(),
                              static_cast<std::size_t>(level.fences[index].sectionCount) + (HasLastPost(level, index) ? 1 : 0),
                              LevelItem{LevelItem::Kind::Fence, index});

            return owners;
        }

        // These three do nothing if the models are there already.
        std::expected<void, std::string> LoadBlockModel(Renderer::RenderSystem& renderSystem, LevelModels& models)
        {
            if (models.block.has_value())
                return {};

            return renderSystem.AddModel(CreateBlockModel(), "Block")
                .transform([&models](Renderer::ModelHandle model) { models.block = model; });
        }

        std::expected<void, std::string> LoadPlantModels(Renderer::RenderSystem& renderSystem, LevelModels& models)
        {
            if (models.plants.has_value())
                return {};

            return LoadModels(renderSystem, PlantNames)
                .transform([&models](const PlantModels& plants) { models.plants = plants; });
        }

        std::expected<void, std::string> LoadPropModels(Renderer::RenderSystem& renderSystem, LevelModels& models)
        {
            if (models.props.has_value())
                return {};

            return LoadProps(renderSystem).transform([&models](PropModels props) { models.props = std::move(props); });
        }

        // Brings the ground to the renderer, or only what is different from the one that it shows already.
        std::expected<void, std::string> ShowGround(const World::GroundMap& map, Renderer::RenderSystem& renderSystem,
                                                    const World::GroundMap* shownGround)
        {
            if (shownGround != nullptr && map.LooksLike(*shownGround))
                return {};

            Renderer::GroundLayout layout{
                .map = Renderer::CreateTextureData(map.GetImage(), Renderer::ColorSpace::Linear),
                .mapSize = map.GetSize(),
                .streams = map.GetStreams(),
            };
            if (shownGround != nullptr)
                return renderSystem.SetGroundLayout(layout);

            std::expected<Renderer::GroundData, std::string> ground =
                Renderer::LoadGround(Platform::GetExecutableDirectory() / "Assets" / "Textures");
            if (!ground.has_value())
                return std::unexpected(ground.error());

            ground->layout = std::move(layout);

            return renderSystem.SetGround(*ground);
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
        for (std::size_t index = 0; index < level.fences.size(); ++index)
            AddFence(level.fences[index], props, HasLastPost(level, index));
        for (const Stream& stream : level.streams)
            if (stream.hasEdgeStones)
                AddEdgeStones(level, stream, props);

        return props;
    }

    void PaintGround(const Level& level, const Renderer::ImageData* paint, std::span<const PropPlace> props,
                     World::GroundMap& map)
    {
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
            map.PaintRoad(ExtendOverEdge(road.points, level), road.width, road.hasGrassStrip);

        // What a designer paints by hand covers everything except the water, so a part of a road can be wiped away.
        if (paint != nullptr)
            map.Paint(*paint);
        for (const Stream& stream : level.streams)
            switch (stream.kind)
            {
                case StreamKind::Brook:
                    map.DigBrook(ExtendOverEdge(stream.points, level), stream.width, stream.fords);
                    break;
                case StreamKind::River:
                    map.DigRiver(ExtendOverEdge(stream.points, level), stream.width);
                    break;
            }
        for (const PropPlace& prop : props)
            if (prop.kind == PropKind::WoodenBridge)
                AddBridge(prop, map);
    }

    World::GroundMap CreateGroundMap(const Level& level, std::span<const PropPlace> props)
    {
        const World::LevelSize size = CalculateLevelSize(level);
        World::GroundMap map(glm::vec2(size.width, size.depth) + static_cast<float>(level.landMargin) * 2.0f);
        PaintGround(level, level.paintedGround.get(), props, map);
        AddWaterStones(props, map);

        return map;
    }

    std::expected<void, std::string> RepaintGround(const Level& level, const Renderer::ImageData* paint, glm::vec2 lowest,
                                                   glm::vec2 highest, World::GroundMap& map,
                                                   Renderer::RenderSystem& renderSystem)
    {
        std::optional<World::GroundMap> part = map.CreatePart(lowest, highest);
        if (!part.has_value())
            return {};

        PaintGround(level, paint, level.props, *part);
        map.Replace(*part);

        return renderSystem.UpdateGroundMap(part->GetImage(), part->GetFirstPixel(), map.GetImage());
    }

    std::expected<void, std::string> LoadAllModels(Renderer::RenderSystem& renderSystem, LevelModels& models)
    {
        return LoadBlockModel(renderSystem, models)
            .and_then([&] { return LoadPlantModels(renderSystem, models); })
            .and_then([&] { return LoadPropModels(renderSystem, models); });
    }

    std::expected<World::GroundMap, std::string> BuildLevel(const Level& level, entt::registry& registry,
                                                            Physics::PhysicsWorld& physics,
                                                            Renderer::RenderSystem& renderSystem, LevelModels& models,
                                                            const World::GroundMap* shownGround)
    {
        std::vector<PropPlace> propPlaces = CollectProps(level);
        World::GroundMap map = CreateGroundMap(level, propPlaces);

        // The groves need to know where roads and water are, and never change the ground themselves.
        const GroveContents groves = GrowGroves(level, propPlaces, map);
        const std::size_t firstGroveProp = propPlaces.size();
        propPlaces.append_range(groves.props);
        std::vector<PlantPlace> plantPlaces = level.plants;
        plantPlaces.append_range(groves.plants);

        if (const auto shown = ShowGround(map, renderSystem, shownGround); !shown.has_value())
            return std::unexpected(shown.error());

        for (const std::vector<glm::vec2>& outline : map.CreateDeepWaterOutlines())
            physics.AddOutline(outline);
        std::vector<glm::vec2> border;
        for (const BorderCorner& corner : level.border)
            border.push_back(corner.place);
        physics.AddBorder(border);

        if (!level.blocks.empty())
        {
            if (const auto loaded = LoadBlockModel(renderSystem, models); !loaded.has_value())
                return std::unexpected(loaded.error());
            AddBlocks(level.blocks, *models.block, registry, physics);
        }

        if (!plantPlaces.empty())
        {
            if (const auto loaded = LoadPlantModels(renderSystem, models); !loaded.has_value())
                return std::unexpected(loaded.error());

            const std::vector<entt::entity> plants = AddPlants(registry, physics, *models.plants, plantPlaces);
            for (std::size_t index = 0; index < plants.size(); ++index)
            {
                const LevelItem owner =
                    index < level.plants.size()
                        ? LevelItem{LevelItem::Kind::Plant, index}
                        : LevelItem{LevelItem::Kind::Grove, groves.grovesOfPlants[index - level.plants.size()]};
                MarkItem(registry, plants[index], owner, CalculatePlantBounds(plantPlaces[index].kind));
                registry.emplace<DrivingObstacle>(plants[index], CreateDrivingObstacle(plantPlaces[index]));
            }
        }

        if (!propPlaces.empty())
        {
            if (const auto loaded = LoadPropModels(renderSystem, models); !loaded.has_value())
                return std::unexpected(loaded.error());

            const std::vector<entt::entity> props = AddProps(registry, physics, *models.props, propPlaces, map);
            for (std::size_t index = 0; index < props.size(); ++index)
                if (DrivingObstacle obstacle = CreateDrivingObstacle(registry, props[index], propPlaces[index]);
                    !obstacle.shapes.empty())
                    registry.emplace<DrivingObstacle>(props[index], std::move(obstacle));
            const auto mark = [&](std::size_t index, const LevelItem& owner)
            { MarkItem(registry, props[index], owner, models.props->bounds[std::to_underlying(propPlaces[index].kind)]); };
            const std::vector<LevelItem> owners = FindOwnersOfProps(level);
            for (std::size_t index = 0; index < owners.size(); ++index)
                mark(index, owners[index]);
            for (std::size_t index = 0; index < groves.props.size(); ++index)
                mark(firstGroveProp + index, LevelItem{LevelItem::Kind::Grove, groves.grovesOfProps[index]});
        }

        return map;
    }
}
