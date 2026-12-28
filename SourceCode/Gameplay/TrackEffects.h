#pragma once

#include "Core/Math/RandomGenerator.h"
#include "Gameplay/FlyingDebris.h"
#include "Gameplay/PuffCloud.h"
#include "Gameplay/TankRig.h"
#include "World/GroundMap.h"

#include <entt/entity/registry.hpp>

#include <array>

namespace SmallCaliber::Gameplay
{
    // A component of a tank whose tracks throw up dust, clods and grass.
    struct TrackEffects
    {
        float previousSpeed = 0.0f; // Of the tank one tick earlier, in meters per second

        // How hard the tracks dig into the ground, from 0 to 1: much when the tank starts or turns, nothing when it rolls on.
        float strain = 0.0f;

        // Less than one thing may be due in a tick. What is left over waits here for the next ones.
        std::array<float, SideCount> duePuffs{};
        std::array<float, SideCount> dueClods{};
        std::array<float, SideCount> dueShreds{};
    };

    // Called after MoveTanks(): throws up what lies under both tracks of every tank, the more, the faster a track runs and the
    // more it digs. Dust rises mostly from sand, less from earth and hardly from the meadow. Clods fly everywhere, but the
    // roots of the grass hold some of them back. Torn blades come only from the meadow.
    void AddTrackEffects(entt::registry& registry, const World::GroundMap& ground, float seconds,
                         Core::RandomGenerator& random, PuffCloud& puffs, FlyingDebris& debris);
}
