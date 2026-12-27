#include "Gameplay/TestGround.h"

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
        constexpr Color LightGrass{82, 124, 48, 0};
        constexpr Color DarkGrass{75, 115, 44, 0};
        constexpr Color Line{98, 137, 64, 0};
        constexpr Color OuterGrass{62, 97, 38, 0};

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

        Renderer::TextureData CreatePixel(const Color& color, Renderer::ColorSpace colorSpace)
        {
            const auto bytes = std::as_bytes(std::span(color));

            return Renderer::CreateTextureData(
                Renderer::ImageData{.width = 1, .height = 1, .pixels = std::vector(bytes.begin(), bytes.end())}, colorSpace);
        }

        // Four squares in two shades with thin lines between them.
        Renderer::TextureData CreateSquares()
        {
            constexpr int Size = 512;
            constexpr int SquareSize = Size / 2;
            constexpr int LineWidth = 4;

            Renderer::ImageData image{.width = Size, .height = Size, .pixels = {}};
            image.pixels.reserve(std::size_t{Size} * Size * Paint.size());
            for (int y = 0; y < Size; ++y)
                for (int x = 0; x < Size; ++x)
                {
                    const bool isLine = x % SquareSize < LineWidth || y % SquareSize < LineWidth;
                    const bool isLight = (x / SquareSize + y / SquareSize) % 2 == 0;
                    for (const std::uint8_t value : isLine ? Line : isLight ? LightGrass : DarkGrass)
                        image.pixels.push_back(std::byte{value});
                }

            return Renderer::CreateTextureData(std::move(image), Renderer::ColorSpace::sRGB);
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

    std::expected<void, std::string> CreateTestGround(entt::registry& registry, Physics::PhysicsWorld& physics,
                                                      Renderer::RenderSystem& renderSystem, std::span<const Block> blocks)
    {
        // The texture shows two squares in each direction.
        constexpr float SquareLength = 5.0f;
        const std::expected<Renderer::ModelHandle, std::string> ground = renderSystem.AddModel(
            CreateSimpleModel(Renderer::CreatePlane(TestGroundSize.width, TestGroundSize.depth, SquareLength * 2.0f),
                              CreateSquares()),
            "Test ground");
        if (!ground.has_value())
            return std::unexpected(ground.error());

        // Large enough to fill every picture at the edge of the level.
        constexpr float OuterGroundLength = 500.0f;
        const std::expected<Renderer::ModelHandle, std::string> outerGround =
            renderSystem.AddModel(CreateSimpleModel(Renderer::CreatePlane(OuterGroundLength, OuterGroundLength, SquareLength),
                                                    CreatePixel(OuterGrass, Renderer::ColorSpace::sRGB)),
                                  "Outer ground");
        if (!outerGround.has_value())
            return std::unexpected(outerGround.error());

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

        addThing(World::Placement{}, World::Appearance{.model = *ground, .isThrowingShadow = false});
        // A little lower, otherwise the two surfaces would flicker through each other.
        addThing(World::Placement{.position = glm::vec3(0.0f, -0.05f, 0.0f)},
                 World::Appearance{.model = *outerGround, .isThrowingShadow = false});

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

        return {};
    }
}
