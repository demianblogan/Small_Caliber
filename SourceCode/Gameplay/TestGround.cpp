#include "Gameplay/TestGround.h"

#include "Platform/ExecutableDirectory.h"
#include "Renderer/GroundData.h"
#include "Renderer/ModelData.h"
#include "World/Components.h"

#include <glm/geometric.hpp>
#include <glm/trigonometric.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string_view>
#include <utility>
#include <vector>

namespace SmallCaliber::Gameplay
{
    namespace
    {
        // Red, green, blue and the amount of paint, as in the color texture of a model.
        using Color = std::array<std::uint8_t, 4>;

        constexpr Color Paint{0, 0, 0, 255};

        // In linear numbers.
        constexpr glm::vec3 Concrete(0.300f, 0.285f, 0.260f);
        constexpr glm::vec3 Brick(0.360f, 0.110f, 0.050f);
        constexpr glm::vec3 Wood(0.330f, 0.190f, 0.075f);

        const std::array Blocks{
            Block{-46.0f, -6.0f, {1.0f, 1.5f, 12.0f}, 0.0f, Concrete},
            Block{-39.0f, -6.0f, {1.0f, 1.5f, 12.0f}, 0.0f, Concrete},
            Block{-42.0f, 13.0f, {12.0f, 1.5f, 1.0f}, 0.0f, Concrete},
            Block{-46.0f, 18.0f, {3.0f, 1.6f, 3.0f}, 20.0f, Wood},
            Block{-42.0f, 22.0f, {2.0f, 1.2f, 2.0f}, 50.0f, Wood},
            Block{-20.0f, -10.0f, {2.0f, 1.2f, 2.0f}, 0.0f, Wood},
            Block{-14.0f, -10.0f, {2.0f, 1.2f, 2.0f}, 0.0f, Wood},
            Block{-8.0f, -10.0f, {2.0f, 1.2f, 2.0f}, 0.0f, Wood},
            Block{-12.0f, 24.0f, {16.0f, 2.0f, 1.2f}, 0.0f, Concrete},
            Block{6.0f, -24.0f, {12.0f, 3.5f, 6.0f}, 0.0f, Brick},
            Block{16.0f, 10.0f, {4.0f, 2.0f, 4.0f}, 45.0f, Concrete},
            Block{36.0f, -2.0f, {12.0f, 1.5f, 1.0f}, -45.0f, Concrete},
            Block{32.0f, 18.0f, {8.0f, 3.0f, 8.0f}, 0.0f, Brick},
            Block{44.0f, 18.0f, {8.0f, 3.0f, 8.0f}, 0.0f, Brick},
            Block{38.0f, -14.0f, {1.0f, 1.5f, 14.0f}, 0.0f, Concrete},
            Block{46.0f, -21.0f, {16.0f, 1.5f, 1.0f}, 0.0f, Concrete},
            Block{50.0f, -4.0f, {3.0f, 1.6f, 3.0f}, 35.0f, Wood},
            Block{46.0f, -1.0f, {2.0f, 1.2f, 2.0f}, 10.0f, Wood},
        };

        constexpr std::array Plants{
            PlantPlace{PlantKind::Oak, 9.5f, -11.0f, 20.0f, 1.0f},
            PlantPlace{PlantKind::Oak, -33.0f, 24.0f, 140.0f, 1.1f},
            PlantPlace{PlantKind::Oak, 33.0f, -22.0f, 250.0f, 1.05f},
            PlantPlace{PlantKind::Pine, -13.0f, 9.0f, 0.0f, 1.0f},
            PlantPlace{PlantKind::Pine, -17.0f, -17.0f, 75.0f, 0.95f},
            PlantPlace{PlantKind::Pine, 31.0f, 26.0f, 200.0f, 1.1f},
            PlantPlace{PlantKind::Birch, -5.5f, 11.5f, 10.0f, 1.0f},
            PlantPlace{PlantKind::Birch, -7.5f, 15.0f, 130.0f, 0.9f},
            PlantPlace{PlantKind::Birch, -20.5f, 12.0f, 80.0f, 1.1f},
            PlantPlace{PlantKind::Birch, 31.5f, -12.0f, 220.0f, 1.0f},
            PlantPlace{PlantKind::Spruce, 15.0f, -16.0f, 0.0f, 1.1f},
            PlantPlace{PlantKind::Spruce, 17.5f, -13.5f, 40.0f, 0.85f},
            PlantPlace{PlantKind::Spruce, 18.5f, -17.5f, 100.0f, 1.0f},
            PlantPlace{PlantKind::Spruce, -25.0f, 20.0f, 60.0f, 1.0f},
            PlantPlace{PlantKind::Hazel, 4.0f, -7.0f, 0.0f, 1.0f},
            PlantPlace{PlantKind::Hazel, -11.0f, 15.5f, 90.0f, 1.15f},
            PlantPlace{PlantKind::Hazel, -34.0f, -3.0f, 200.0f, 1.0f},
            PlantPlace{PlantKind::DogRose, 6.0f, -5.0f, 30.0f, 1.0f},
            PlantPlace{PlantKind::DogRose, -8.0f, 5.5f, 160.0f, 1.1f},
            PlantPlace{PlantKind::DogRose, 31.5f, 9.3f, 280.0f, 1.0f},
            PlantPlace{PlantKind::Juniper, 1.5f, -9.5f, 0.0f, 1.0f},
            PlantPlace{PlantKind::Juniper, 13.0f, -7.0f, 120.0f, 1.1f},
            PlantPlace{PlantKind::Juniper, -17.5f, 15.0f, 45.0f, 1.0f},
        };

        constexpr std::array Rocks{
            PropPlace{PropKind::Boulder, 3.2f, -15.2f, 20.0f, 1.0f},
            PropPlace{PropKind::FlatBoulder, 5.9f, -14.0f, 80.0f, 0.70f},
            PropPlace{PropKind::FlatBoulder, -24.5f, 6.5f, 0.0f, 1.0f},
            PropPlace{PropKind::Boulder, -22.8f, 8.6f, 210.0f, 0.65f},
            PropPlace{PropKind::Boulder, 17.5f, 20.5f, 120.0f, 1.2f},
            PropPlace{PropKind::FlatBoulder, 43.0f, -9.0f, 300.0f, 1.1f},
            PropPlace{PropKind::Boulder, -52.0f, 24.0f, 60.0f, 1.1f},
        };

        // As in the plan of level 1, see Documentation/LEVELS.md.
        constexpr std::array Things{
            // The camp
            PropPlace{PropKind::ArmyTent, -45.5f, -25.6f, 0.0f, 1.0f},
            PropPlace{PropKind::RidgeTent, -39.4f, -25.4f, 14.0f, 1.0f},
            PropPlace{PropKind::Campfire, -44.5f, -19.0f, 0.0f, 1.0f},
            PropPlace{PropKind::SandbagArc, -50.8f, -16.6f, 0.0f, 1.0f},
            PropPlace{PropKind::SandbagArc, -38.2f, -16.6f, 0.0f, 1.0f},
            PropPlace{PropKind::SandbagWall, -55.6f, -20.0f, 75.0f, 1.0f},
            PropPlace{PropKind::SandbagWall, -33.2f, -20.5f, 105.0f, 1.0f},
            PropPlace{PropKind::Crate, -50.2f, -25.8f, 15.0f, 1.0f},
            PropPlace{PropKind::Crate, -49.9f, -24.3f, -20.0f, 0.75f},
            PropPlace{PropKind::Crate, -42.3f, -23.4f, -25.0f, 0.85f},
            PropPlace{PropKind::Barrel, -53.6f, -24.2f, 0.0f, 1.0f},
            PropPlace{PropKind::Barrel, -52.8f, -24.7f, 70.0f, 1.0f},
            PropPlace{PropKind::BlueBarrel, -53.2f, -23.4f, 130.0f, 1.0f},
            PropPlace{PropKind::BlueBarrel, -35.9f, -23.8f, 0.0f, 1.0f},

            // The clearing
            PropPlace{PropKind::LogPile, 49.5f, -16.0f, 72.0f, 1.0f},
            PropPlace{PropKind::ThickLogs, 53.6f, -10.0f, -24.0f, 1.0f},
            PropPlace{PropKind::Stump, 44.6f, -17.2f, 0.0f, 1.0f},
            PropPlace{PropKind::Stump, 48.0f, -8.4f, 130.0f, 0.85f},
            PropPlace{PropKind::Stump, 41.2f, -13.6f, 220.0f, 0.9f},
            PropPlace{PropKind::StumpWithAxe, 47.0f, -12.4f, 0.0f, 1.0f},

            // The pasture and the fork of the road
            PropPlace{PropKind::HayBale, 11.2f, -4.4f, 20.0f, 1.0f},
            PropPlace{PropKind::HayBale, 16.4f, -4.8f, -50.0f, 1.0f},
            PropPlace{PropKind::Signpost, -1.4f, -6.4f, 0.0f, 1.0f},
        };

        constexpr std::array Fences{
            FenceRow{PropKind::RailFence, 9.0f, -1.8f, 0.0f, 5},    // North of the road
            FenceRow{PropKind::RailFence, -23.0f, 2.8f, 10.0f, 5},  // South of it
            FenceRow{PropKind::PicketFence, 6.0f, 7.4f, 0.0f, 3},   // At the sand
            FenceRow{PropKind::PicketFence, 30.0f, 11.8f, 0.0f, 4}, // Before the brick blocks
            FenceRow{PropKind::PicketFence, 40.0f, 11.8f, 0.0f, 4},
        };

        // From the upper to the lower edge, through the road.
        constexpr std::array Brook{glm::vec2(-27.0f, -40.0f), glm::vec2(-27.5f, -28.0f), glm::vec2(-29.6f, -18.0f),
                                   glm::vec2(-28.4f, -8.0f),  glm::vec2(-30.6f, 1.6f),   glm::vec2(-29.8f, 11.0f),
                                   glm::vec2(-31.0f, 19.0f),  glm::vec2(-28.6f, 27.0f),  glm::vec2(-29.5f, 40.0f)};
        constexpr glm::vec2 BrookFord(-30.6f, 1.6f); // Where the road leads through it

        // Too deep for a tank. The road crosses it on a bridge.
        constexpr std::array River{glm::vec2(27.0f, -40.0f), glm::vec2(26.4f, -28.0f), glm::vec2(24.8f, -16.0f),
                                   glm::vec2(25.3f, -5.0f),  glm::vec2(24.5f, 3.05f),  glm::vec2(23.5f, 13.0f),
                                   glm::vec2(23.2f, 22.0f),  glm::vec2(24.5f, 40.0f)};
        constexpr PropPlace RiverBridge{PropKind::WoodenBridge, 24.5f, 3.05f, -5.7f, 1.0f};

        constexpr float BrookWidth = 3.5f;
        constexpr float RiverWidth = 7.0f;

        // Small ones at the edge of the water, in no order. The place of a ford or a bridge stays free.
        void AddEdgeStones(std::span<const glm::vec2> points, float width, glm::vec2 freePlace, std::vector<PropPlace>& props)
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

            const std::vector<glm::vec2> curve = World::CreateCurve(points);
            for (std::size_t index = 0; index + CurveStep < curve.size(); index += CurveStep)
            {
                if (glm::distance(curve[index], freePlace) < FreeReach)
                    continue;

                const glm::vec2 direction = glm::normalize(curve[index + 1] - curve[index]);
                const EdgeStone& stone = Stones[index / CurveStep % Stones.size()];
                const glm::vec2 place =
                    curve[index] + glm::vec2(-direction.y, direction.x) * (stone.side * (width * 0.5f + stone.distance));
                props.push_back(
                    PropPlace{PropKind::Boulder, place.x, place.y, static_cast<float>(index) * 47.0f, stone.scale});
            }
        }

        // Two rows of stones across the brook show the way through the ford, and others lie along the banks and in the water.
        void AddBrookStones(std::vector<PropPlace>& props)
        {
            constexpr float HalfFordLength = 2.6f;
            constexpr float StoneDistance = 0.95f;
            for (const float row : {-1.0f, 1.0f})
                for (int stone = 0; stone < 4; ++stone)
                {
                    const float side = (static_cast<float>(stone) - 1.5f) * StoneDistance;
                    props.push_back(PropPlace{
                        .kind = stone % 2 == 0 ? PropKind::Boulder : PropKind::FlatBoulder,
                        .x = BrookFord.x + side - 0.1f * row,
                        .z = BrookFord.y + row * HalfFordLength + 0.1f * static_cast<float>(stone % 2),
                        .headingInDegrees = 70.0f * static_cast<float>(stone) + 40.0f * row,
                        .scale = stone % 2 == 0 ? 0.28f : 0.26f,
                    });
                }

            // The first two stop a tank.
            props.push_back(PropPlace{PropKind::Boulder, -28.7f, -12.4f, 30.0f, 0.55f});
            props.push_back(PropPlace{PropKind::Boulder, -30.9f, 16.2f, 200.0f, 0.52f});
            props.push_back(PropPlace{PropKind::FlatBoulder, -29.7f, -11.0f, 110.0f, 0.32f});
            props.push_back(PropPlace{PropKind::Boulder, -29.4f, -4.6f, 260.0f, 0.34f});
            props.push_back(PropPlace{PropKind::Boulder, -29.7f, 9.0f, 80.0f, 0.36f});

            AddEdgeStones(Brook, BrookWidth, BrookFord, props);
        }

        void AddRiverThings(std::vector<PropPlace>& props)
        {
            props.push_back(RiverBridge);

            // They stand deep, so only their tops are seen.
            props.push_back(PropPlace{PropKind::Boulder, 25.9f, -11.5f, 50.0f, 0.95f});
            props.push_back(PropPlace{PropKind::FlatBoulder, 22.4f, 17.0f, 150.0f, 1.0f});
            AddEdgeStones(River, RiverWidth, glm::vec2(RiverBridge.x, RiverBridge.z), props);
        }

        // A road from the left to the right edge with a path that turns off to the top, and two places with sand. None of them
        // leads through a block.
        World::GroundMap CreateGroundMap(bool hasWater)
        {
            constexpr std::array Road{glm::vec2(-70.0f, 6.0f),  glm::vec2(-52.0f, 6.0f), glm::vec2(-38.0f, 5.0f),
                                      glm::vec2(-24.0f, -2.0f), glm::vec2(-6.0f, -3.0f), glm::vec2(8.0f, 2.0f),
                                      glm::vec2(24.0f, 3.0f),   glm::vec2(38.0f, 5.0f),  glm::vec2(54.0f, 8.0f),
                                      glm::vec2(70.0f, 5.0f)};
            constexpr std::array Path{glm::vec2(-6.0f, -3.0f), glm::vec2(-3.0f, -11.0f), glm::vec2(-3.5f, -21.0f),
                                      glm::vec2(-7.0f, -40.0f)};

            constexpr std::array Camp{glm::vec2(-50.0f, -21.0f), glm::vec2(-39.0f, -21.0f)}; // Trampled by soldiers

            World::GroundMap map(glm::vec2(128.0f, 72.0f)); // A little more than the camera shows
            map.PaintRoad(Camp, 13.0f, false);
            map.PaintRoad(Path, 3.0f, false);
            map.PaintRoad(Road, 4.4f, true);
            map.PaintSand(glm::vec2(13.0f, 15.5f), glm::vec2(11.0f, 5.5f), 0.15f);
            map.PaintSand(glm::vec2(4.0f, 12.5f), glm::vec2(5.0f, 3.5f), 0.5f);
            map.PaintSand(glm::vec2(-24.5f, -14.5f), glm::vec2(6.0f, 4.5f), -0.3f);
            if (!hasWater)
                return map;

            map.DigBrook(Brook, BrookWidth, std::span(&BrookFord, 1));
            map.DigRiver(River, RiverWidth);
            AddBridge(RiverBridge, map);

            // As wide as the rocks are where they come out of the water. In the river only their narrower tops do.
            constexpr float RockRadius = 1.43f;
            constexpr float DeepRockRadius = 1.15f;
            constexpr float DeepWater = 0.6f;
            for (const PropPlace& prop : GetTestGroundProps())
                if (prop.kind == PropKind::Boulder || prop.kind == PropKind::FlatBoulder)
                {
                    const glm::vec2 place(prop.x, prop.z);
                    const bool isDeep = map.ReadWaterDepth(place) > DeepWater;
                    map.AddWaterStone(place, (isDeep ? DeepRockRadius : RockRadius) * prop.scale);
                }

            return map;
        }

        Renderer::TextureData CreatePixel(const Color& color, Renderer::ColorSpace colorSpace)
        {
            const auto bytes = std::as_bytes(std::span(color));

            return Renderer::CreateTextureData(
                Renderer::ImageData{.width = 1, .height = 1, .pixels = std::vector(bytes.begin(), bytes.end())}, colorSpace);
        }

        // A model of one mesh whose surface is flat and dull everywhere.
        Renderer::ModelData CreateSimpleModel(Renderer::MeshData mesh, Renderer::TextureData colorTexture)
        {
            Renderer::ModelData model;
            model.nodes.push_back(Renderer::ModelNode{.name = "Root", .parent = std::nullopt, .mesh = 0});
            model.meshes.push_back(std::move(mesh));
            model.colorTexture = std::move(colorTexture);
            // Open to the sky, rough, not metal
            model.surfaceTexture = CreatePixel({255, 235, 0, 255}, Renderer::ColorSpace::Linear);
            // Straight out of the surface
            model.normalTexture = CreatePixel({128, 128, 255, 255}, Renderer::ColorSpace::Linear);

            return model;
        }
    }

    std::span<const Block> GetTestGroundBlocks() noexcept
    {
        return Blocks;
    }

    std::span<const PlantPlace> GetTestGroundPlants() noexcept
    {
        return Plants;
    }

    std::vector<PropPlace> GetTestGroundProps()
    {
        std::vector<PropPlace> props(Rocks.begin(), Rocks.end());
        props.append_range(Things);
        for (const FenceRow& fence : Fences)
            AddFence(fence, props);
        AddBrookStones(props);
        AddRiverThings(props);

        return props;
    }

    std::expected<World::GroundMap, std::string> CreateTestGround(entt::registry& registry, Physics::PhysicsWorld& physics,
                                                                  Renderer::RenderSystem& renderSystem,
                                                                  std::span<const Block> blocks, bool hasWater)
    {
        std::expected<Renderer::GroundData, std::string> ground =
            Renderer::LoadGround(Platform::GetExecutableDirectory() / "Assets" / "Textures");
        if (!ground.has_value())
            return std::unexpected(ground.error());

        World::GroundMap map = CreateGroundMap(hasWater);
        ground->map = Renderer::CreateTextureData(map.GetImage(), Renderer::ColorSpace::Linear);
        ground->mapSize = map.GetSize();
        ground->streams = map.GetStreams();

        if (const auto set = renderSystem.SetGround(*ground); !set.has_value())
            return std::unexpected(set.error());

        const std::expected<Renderer::ModelHandle, std::string> block = renderSystem.AddModel(
            CreateSimpleModel(Renderer::CreateCube(1.0f), CreatePixel(Paint, Renderer::ColorSpace::sRGB)), "Block");
        if (!block.has_value())
            return std::unexpected(block.error());

        const auto addThing = [&registry](const World::Placement& placement, const World::Appearance& appearance)
        {
            const entt::entity thing = registry.create();
            registry.emplace<World::Placement>(thing, placement);
            registry.emplace<World::Appearance>(thing, appearance);
        };

        for (const Block& description : blocks)
        {
            const World::Placement placement{
                .position = glm::vec3(description.x, description.size.y * 0.5f, description.z),
                .heading = glm::radians(description.headingInDegrees),
                .scale = description.size,
            };
            addThing(placement, World::Appearance{.model = *block, .paintColor = description.color});
            physics.AddObstacle(Physics::Box{.position = placement.position,
                                             .size = glm::vec2(placement.scale.x, placement.scale.z),
                                             .heading = placement.heading});
        }

        for (const std::vector<glm::vec2>& outline : map.CreateDeepWaterOutlines())
            physics.AddOutline(outline);

        physics.AddBorder(glm::vec2(TestGroundSize.width, TestGroundSize.depth));

        return map;
    }
}
