#include "Gameplay/TestGround.h"

#include "Platform/ExecutableDirectory.h"
#include "Renderer/GroundData.h"
#include "Renderer/ModelData.h"
#include "World/Components.h"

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
            Block{-48.0f, -20.0f, {10.0f, 3.0f, 7.0f}, 0.0f, Brick},
            Block{-36.0f, -22.0f, {5.0f, 2.5f, 5.0f}, 0.0f, Brick},
            Block{-46.0f, -6.0f, {1.0f, 1.5f, 12.0f}, 0.0f, Concrete},
            Block{-39.0f, -6.0f, {1.0f, 1.5f, 12.0f}, 0.0f, Concrete},
            Block{-30.0f, 14.0f, {14.0f, 1.5f, 1.0f}, 30.0f, Concrete},
            Block{-46.0f, 18.0f, {3.0f, 1.6f, 3.0f}, 20.0f, Wood},
            Block{-42.0f, 22.0f, {2.0f, 1.2f, 2.0f}, 50.0f, Wood},
            Block{-20.0f, -10.0f, {2.0f, 1.2f, 2.0f}, 0.0f, Wood},
            Block{-14.0f, -10.0f, {2.0f, 1.2f, 2.0f}, 0.0f, Wood},
            Block{-8.0f, -10.0f, {2.0f, 1.2f, 2.0f}, 0.0f, Wood},
            Block{-12.0f, 24.0f, {16.0f, 2.0f, 1.2f}, 0.0f, Concrete},
            Block{6.0f, -24.0f, {12.0f, 3.5f, 6.0f}, 0.0f, Brick},
            Block{16.0f, 10.0f, {4.0f, 2.0f, 4.0f}, 45.0f, Concrete},
            Block{20.0f, -8.0f, {12.0f, 1.5f, 1.0f}, -45.0f, Concrete},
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
            PlantPlace{PlantKind::Oak, 29.0f, -21.0f, 250.0f, 1.05f},
            PlantPlace{PlantKind::Pine, -13.0f, 9.0f, 0.0f, 1.0f},
            PlantPlace{PlantKind::Pine, -17.0f, -17.0f, 75.0f, 0.95f},
            PlantPlace{PlantKind::Pine, 28.0f, 25.0f, 200.0f, 1.1f},
            PlantPlace{PlantKind::Birch, -5.5f, 11.5f, 10.0f, 1.0f},
            PlantPlace{PlantKind::Birch, -7.5f, 15.0f, 130.0f, 0.9f},
            PlantPlace{PlantKind::Birch, -20.5f, 12.0f, 80.0f, 1.1f},
            PlantPlace{PlantKind::Birch, 27.5f, -4.5f, 220.0f, 1.0f},
            PlantPlace{PlantKind::Spruce, 15.0f, -16.0f, 0.0f, 1.1f},
            PlantPlace{PlantKind::Spruce, 17.5f, -13.5f, 40.0f, 0.85f},
            PlantPlace{PlantKind::Spruce, 18.5f, -17.5f, 100.0f, 1.0f},
            PlantPlace{PlantKind::Spruce, -25.0f, 20.0f, 60.0f, 1.0f},
            PlantPlace{PlantKind::Hazel, 4.0f, -7.0f, 0.0f, 1.0f},
            PlantPlace{PlantKind::Hazel, -11.0f, 15.5f, 90.0f, 1.15f},
            PlantPlace{PlantKind::Hazel, -34.0f, -3.0f, 200.0f, 1.0f},
            PlantPlace{PlantKind::DogRose, 6.0f, -5.0f, 30.0f, 1.0f},
            PlantPlace{PlantKind::DogRose, -8.0f, 5.5f, 160.0f, 1.1f},
            PlantPlace{PlantKind::DogRose, 26.0f, 9.5f, 280.0f, 1.0f},
            PlantPlace{PlantKind::Juniper, 1.5f, -9.5f, 0.0f, 1.0f},
            PlantPlace{PlantKind::Juniper, 13.0f, -7.0f, 120.0f, 1.1f},
            PlantPlace{PlantKind::Juniper, -17.5f, 15.0f, 45.0f, 1.0f},
        };

        constexpr std::array Rocks{
            PropPlace{PropKind::Boulder, 3.2f, -15.2f, 20.0f, 1.0f},
            PropPlace{PropKind::FlatBoulder, 5.9f, -14.0f, 80.0f, 0.70f},
            PropPlace{PropKind::FlatBoulder, -24.5f, 6.5f, 0.0f, 1.0f},
            PropPlace{PropKind::Boulder, -22.8f, 8.6f, 210.0f, 0.65f},
            PropPlace{PropKind::Boulder, 23.5f, 15.0f, 120.0f, 1.2f},
            PropPlace{PropKind::FlatBoulder, 43.0f, -9.0f, 300.0f, 1.1f},
            PropPlace{PropKind::Boulder, -52.0f, 24.0f, 60.0f, 1.1f},
        };

        constexpr std::array Fences{
            FenceRow{PropKind::RailFence, 9.0f, -1.8f, 0.0f, 5},    // North of the road
            FenceRow{PropKind::RailFence, -23.0f, 2.8f, 10.0f, 5},  // South of it
            FenceRow{PropKind::PicketFence, 6.0f, 7.4f, 0.0f, 3},   // At the sand
            FenceRow{PropKind::PicketFence, 28.0f, 11.8f, 0.0f, 4}, // Before the brick blocks
            FenceRow{PropKind::PicketFence, 40.0f, 11.8f, 0.0f, 4},
        };

        // A road from the left to the right edge with a path that turns off to the top, and two places with sand. None of them
        // leads through a block.
        World::GroundMap CreateGroundMap()
        {
            constexpr std::array Road{glm::vec2(-70.0f, 6.0f),  glm::vec2(-52.0f, 6.0f), glm::vec2(-38.0f, 5.0f),
                                      glm::vec2(-24.0f, -2.0f), glm::vec2(-6.0f, -3.0f), glm::vec2(8.0f, 2.0f),
                                      glm::vec2(24.0f, 3.0f),   glm::vec2(38.0f, 5.0f),  glm::vec2(54.0f, 8.0f),
                                      glm::vec2(70.0f, 5.0f)};
            constexpr std::array Path{glm::vec2(-6.0f, -3.0f), glm::vec2(-3.0f, -11.0f), glm::vec2(-3.5f, -21.0f),
                                      glm::vec2(-7.0f, -40.0f)};

            World::GroundMap map(glm::vec2(128.0f, 72.0f)); // A little more than the camera shows
            map.PaintRoad(Path, 3.0f, false);
            map.PaintRoad(Road, 4.4f, true);
            map.PaintSand(glm::vec2(13.0f, 15.5f), glm::vec2(11.0f, 5.5f), 0.15f);
            map.PaintSand(glm::vec2(4.0f, 12.5f), glm::vec2(5.0f, 3.5f), 0.5f);
            map.PaintSand(glm::vec2(-29.0f, -15.0f), glm::vec2(8.0f, 5.0f), -0.3f);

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
        for (const FenceRow& fence : Fences)
            AddFence(fence, props);

        return props;
    }

    std::expected<World::GroundMap, std::string> CreateTestGround(entt::registry& registry, Physics::PhysicsWorld& physics,
                                                                  Renderer::RenderSystem& renderSystem,
                                                                  std::span<const Block> blocks)
    {
        std::expected<Renderer::GroundData, std::string> ground =
            Renderer::LoadGround(Platform::GetExecutableDirectory() / "Assets" / "Textures");
        if (!ground.has_value())
            return std::unexpected(ground.error());

        World::GroundMap map = CreateGroundMap();
        ground->map = Renderer::CreateTextureData(map.GetImage(), Renderer::ColorSpace::Linear);
        ground->mapSize = map.GetSize();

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

        physics.AddBorder(glm::vec2(TestGroundSize.width, TestGroundSize.depth));

        return map;
    }
}
