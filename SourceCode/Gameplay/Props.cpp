#include "Gameplay/Props.h"

#include "World/Components.h"

#include <glm/trigonometric.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

#include <cassert>
#include <cmath>
#include <utility>

namespace SmallCaliber::Gameplay
{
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
            registry.emplace<World::Appearance>(prop, World::Appearance{.model = models[std::to_underlying(place.kind)]});

            if (const float radius = GetRockRadius(place.kind); radius > 0.0f)
                physics.AddRoundObstacle(position, radius * place.scale);
        }
    }
}
