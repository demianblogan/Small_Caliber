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
