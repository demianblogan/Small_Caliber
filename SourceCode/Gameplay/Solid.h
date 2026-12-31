#pragma once

#include "Physics/PhysicsWorld.h"

#include <entt/entity/registry.hpp>

#include <vector>

namespace SmallCaliber::Gameplay
{
    // What a shell can hit. The material decides what flies away.
    enum class Material
    {
        // Of the ground
        Meadow,
        Earth,
        Sand, // Sandbags, too
        Water,

        Stone,
        Wood,
        Metal,
        Cloth,
        Straw,
    };

    // A component of everything that stops a shell.
    struct Solid
    {
        Material material = Material::Stone;
        std::vector<Physics::BodyHandle> bodies;
    };

    // The thing that a body belongs to, or null.
    [[nodiscard]] entt::entity FindSolid(const entt::registry& registry, Physics::BodyHandle body);
}
