#include "Gameplay/Props.h"

#include "Gameplay/ModelLoading.h"
#include "World/Components.h"

#include <glm/trigonometric.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

#include <cassert>
#include <cmath>
#include <cstddef>
#include <utility>

namespace SmallCaliber::Gameplay
{
    namespace
    {
        // In linear numbers.
        glm::vec3 GetSplinterColor(PropKind kind)
        {
            if (kind == PropKind::PicketFence || kind == PropKind::PicketFencePost)
                return glm::vec3(0.66f, 0.62f, 0.54f);

            return glm::vec3(0.42f, 0.25f, 0.11f);
        }
    }

    float GetRockRadius(PropKind kind) noexcept
    {
        // The models have these measures, see Tools/Props/MakeProps.py.
        switch (kind)
        {
            case PropKind::Boulder:
                return 1.50f;
            case PropKind::FlatBoulder:
                return 1.55f;
            default:
                return 0.0f;
        }
    }

    std::expected<PropModels, std::string> LoadProps(Renderer::RenderSystem& renderSystem)
    {
        PropModels props;
        const auto findPieces = [&](std::size_t index, const Renderer::ModelData& model)
        {
            if (GetRockRadius(static_cast<PropKind>(index)) == 0.0f)
                props.fencePieces[index] = FindFencePieces(model);
        };

        const auto handles = LoadModels(renderSystem, PropNames, findPieces);
        if (!handles.has_value())
            return std::unexpected(handles.error());

        props.handles = *handles;

        return props;
    }

    void AddFence(const FenceRow& row, std::vector<PropPlace>& places)
    {
        assert(row.section == PropKind::RailFence || row.section == PropKind::PicketFence);

        const float heading = glm::radians(row.headingInDegrees);
        const glm::vec2 direction(std::cos(heading), -std::sin(heading));
        const auto add = [&](PropKind kind, float distance)
        {
            places.push_back(PropPlace{.kind = kind,
                                       .x = row.x + direction.x * distance,
                                       .z = row.z + direction.y * distance,
                                       .headingInDegrees = row.headingInDegrees});
        };

        for (int section = 0; section < row.sectionCount; ++section)
            add(row.section, (static_cast<float>(section) + 0.5f) * FenceSectionLength); // Its middle

        const PropKind post = row.section == PropKind::RailFence ? PropKind::RailFencePost : PropKind::PicketFencePost;
        add(post, static_cast<float>(row.sectionCount) * FenceSectionLength);
    }

    void AddProps(entt::registry& registry, Physics::PhysicsWorld& physics, const PropModels& models,
                  std::span<const PropPlace> places)
    {
        for (const PropPlace& place : places)
        {
            const glm::vec3 position(place.x, 0.0f, place.z);
            const entt::entity prop = registry.create();
            registry.emplace<World::Placement>(prop, World::Placement{
                                                         .position = position,
                                                         .heading = glm::radians(place.headingInDegrees),
                                                         .scale = glm::vec3(place.scale),
                                                     });
            registry.emplace<World::Appearance>(prop,
                                                World::Appearance{.model = models.handles[std::to_underlying(place.kind)]});

            if (const float radius = GetRockRadius(place.kind); radius > 0.0f)
            {
                physics.AddRoundObstacle(position, radius * place.scale);
                continue;
            }

            assert(place.scale == 1.0f);
            Fence& fence = registry.emplace<Fence>(prop, Fence{.splinterColor = GetSplinterColor(place.kind)});
            for (const FencePieceShape& shape : models.fencePieces[std::to_underlying(place.kind)])
                fence.pieces.push_back(Fence::Piece{.shape = shape});
        }
    }
}
