#include "Editor/CatalogPictures.h"

#include "Editor/GroveChanges.h"
#include "Editor/LevelFiles.h"
#include "Editor/ThingCatalog.h"
#include "Gameplay/Level.h"
#include "Gameplay/LevelBuilding.h"
#include "Renderer/Scene.h"
#include "World/GroundMap.h"

#include <glm/common.hpp>
#include <glm/ext/matrix_transform.hpp>
#include <glm/geometric.hpp>
#include <glm/trigonometric.hpp>
#include <glm/vec3.hpp>

#include <algorithm>
#include <cmath>
#include <limits>
#include <utility>
#include <vector>

namespace SmallCaliber::Editor
{
    namespace
    {
        // In meters. Every thing is shown as large as its square allows.
        constexpr float SquareSize = 4.0f;
        constexpr float ThingSize = SquareSize * 0.88f;
        constexpr float FloorHeight = 0.1f; // Over the meadow and the water of the level

        constexpr float CameraHeadingInDegrees = 40.0f; // Down from the horizon
        constexpr float CameraDistance = 1000.0f;       // So far that all things are seen from the same side

        // Away from the tank of the player, where nothing grows.
        constexpr glm::vec2 PlaceOnMeadow(15.0f, 0.0f);

        // As if the camera had gone a little to the side.
        constexpr float ThingHeadingInDegrees = 30.0f;

        Renderer::SceneLight CreateLight()
        {
            return Renderer::SceneLight{
                .sun = {.heightInDegrees = 62.0f,
                        .headingInDegrees = 220.0f,
                        .color = {1.0f, 0.95f, 0.88f},
                        .brightness = 3.6f},
                .sky = {.zenithColor = {0.35f, 0.4f, 0.48f},
                        .horizonColor = {0.45f, 0.48f, 0.5f},
                        .groundColor = {0.15f, 0.15f, 0.13f},
                        .brightness = 1.0f},
                .clouds = {.shadowStrength = 0},
            };
        }
    }

    std::expected<CatalogPictures, std::string> CatalogPictures::Take(const Gameplay::GameSession& session,
                                                                      Renderer::RenderSystem& renderSystem,
                                                                      Platform::WindowSize pictureSize)
    {
        std::vector<ThingKind> kinds;
        for (const ThingGroup& group : GetThingGroups())
            kinds.append_range(group.kinds);

        const float aspectRatio =
            static_cast<float>(std::max(pictureSize.width, 1)) / static_cast<float>(std::max(pictureSize.height, 1));
        CatalogPictures pictures;
        pictures.m_columnCount =
            static_cast<std::size_t>(std::ceil(std::sqrt(static_cast<float>(kinds.size()) * aspectRatio)));
        pictures.m_rowCount = (kinds.size() + pictures.m_columnCount - 1) / pictures.m_columnCount;
        const glm::vec2 counts(pictures.m_columnCount, pictures.m_rowCount);
        const float squaresInHeight = std::max(counts.y, counts.x / aspectRatio);
        pictures.m_partSize = glm::vec2(1.0f / (squaresInHeight * aspectRatio), 1.0f / squaresInHeight);

        const float angle = glm::radians(CameraHeadingInDegrees);
        const glm::vec3 middle(0.0f, FloorHeight, 0.0f);
        Renderer::Scene scene;
        scene.camera = Renderer::Camera{
            .position = middle + glm::vec3(0.0f, std::sin(angle), std::cos(angle)) * CameraDistance,
            .target = middle,
            .verticalFieldOfView = 2.0f * std::atan(squaresInHeight * SquareSize * 0.5f / CameraDistance),
            .nearDistance = CameraDistance * 0.9f,
            .farDistance = CameraDistance * 1.1f,
        };
        scene.light = CreateLight();
        scene.isGrassVolumetric = false;
        scene.antiAliasing = Renderer::AntiAliasing::Off; // The pictures are shown much smaller than they are
        scene.postEffects.isVignetteOn = false;
        scene.postEffects.isBloomOn = false; // Nothing burns there

        // An empty meadow, because the level may have water just where the things would stand.
        const Gameplay::Level meadow = CreateNewLevel("Meadow");
        const World::GroundMap ground = Gameplay::CreateGroundMap(meadow, {});

        constexpr float FloorThickness = 0.05f;
        Gameplay::Level floor;
        floor.blocks.push_back(
            Gameplay::Block{.size = glm::vec3(200.0f, FloorThickness, 200.0f), .color = glm::vec3(0.05f, 0.075f, 0.055f)});
        session.AddPreview(floor, ground, scene);
        scene.objects.back().transform = glm::translate(glm::mat4(1.0f), glm::vec3(0.0f, FloorHeight - FloorThickness, 0.0f)) *
                                         scene.objects.back().transform;
        scene.objects.back().isThrowingShadow = false; // It would cover the whole shadow map

        const Renderer::CameraAxes axes = Renderer::CalculateAxes(scene.camera);
        for (std::size_t index = 0; index < kinds.size(); ++index)
        {
            const std::size_t firstObject = scene.objects.size();
            Gameplay::Level things =
                AddThing(Gameplay::Level{}, kinds[index],
                         Gameplay::ItemPlace{.place = PlaceOnMeadow, .headingInDegrees = ThingHeadingInDegrees});
            if (!things.groves.empty())
                things = GrowNewGrove(meadow, things.groves.front(), ground);
            const Renderer::Bounds bounds = session.AddPreview(things, ground, scene);

            // The rectangle that the thing takes in the picture, in meters.
            glm::vec2 lowest(std::numeric_limits<float>::max());
            glm::vec2 highest(std::numeric_limits<float>::lowest());
            for (const float x : {bounds.lowest.x, bounds.highest.x})
                for (const float y : {bounds.lowest.y, bounds.highest.y})
                    for (const float z : {bounds.lowest.z, bounds.highest.z})
                    {
                        const glm::vec3 corner(x, y, z);
                        const glm::vec2 place(glm::dot(corner, axes.right), glm::dot(corner, axes.up));
                        lowest = glm::min(lowest, place);
                        highest = glm::max(highest, place);
                    }
            const glm::vec2 size = highest - lowest;
            const float scale = ThingSize / std::max(size.x, size.y);

            // Its middle comes to the middle of the square. The floor is seen from the side, so a way along it looks shorter.
            const glm::vec2 square(static_cast<float>(index % pictures.m_columnCount),
                                   static_cast<float>(index / pictures.m_columnCount));
            const glm::vec2 goal =
                glm::vec2(square.x - (counts.x - 1.0f) * 0.5f, (counts.y - 1.0f) * 0.5f - square.y) * SquareSize;
            const glm::vec2 way = goal - (lowest + highest) * 0.5f * scale;
            const glm::vec3 place(way.x, FloorHeight, -way.y / std::sin(angle));
            const glm::mat4 placed = glm::scale(glm::translate(glm::mat4(1.0f), place), glm::vec3(scale));
            for (std::size_t object = firstObject; object < scene.objects.size(); ++object)
                scene.objects[object].transform = placed * scene.objects[object].transform;
        }

        std::expected<Renderer::ImageData, std::string> image = renderSystem.TakePicture(scene, pictureSize);
        if (!image.has_value())
            return std::unexpected(image.error());

        constexpr std::size_t BytesPerPixel = 4;
        for (std::size_t alpha = BytesPerPixel - 1; alpha < image->pixels.size(); alpha += BytesPerPixel)
            image->pixels[alpha] = std::byte{255};

        const std::expected<std::uint64_t, std::string> texture =
            renderSystem.AddInterfacePicture(std::move(*image), "Pictures of the catalog");
        if (!texture.has_value())
            return std::unexpected(texture.error());

        pictures.m_texture = *texture;

        return pictures;
    }

    std::uint64_t CatalogPictures::GetTexture() const noexcept
    {
        return m_texture;
    }

    CatalogPictures::Part CatalogPictures::FindPart(std::size_t thing) const noexcept
    {
        const glm::vec2 square(static_cast<float>(thing % m_columnCount), static_cast<float>(thing / m_columnCount));
        const glm::vec2 start = glm::vec2(0.5f) + (square - glm::vec2(m_columnCount, m_rowCount) * 0.5f) * m_partSize;

        return Part{.start = start, .end = start + m_partSize};
    }
}
