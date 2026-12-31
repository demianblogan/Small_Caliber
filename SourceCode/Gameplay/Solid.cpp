#include "Gameplay/Solid.h"

#include <algorithm>

namespace SmallCaliber::Gameplay
{
    entt::entity FindSolid(const entt::registry& registry, Physics::BodyHandle body)
    {
        for (const auto [entity, solid] : registry.view<const Solid>().each())
            if (std::ranges::contains(solid.bodies, body))
                return entity;

        return entt::null;
    }
}
