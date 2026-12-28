#pragma once

#include "Core/Math/RandomGenerator.h"
#include "Gameplay/PuffCloud.h"
#include "Gameplay/TankRig.h"
#include "World/GroundMap.h"

#include <entt/entity/registry.hpp>

#include <array>

namespace SmallCaliber::Gameplay
{
    // A component of a tank whose tracks throw up dust.
    struct TrackDust
    {
        float previousSpeed = 0.0f; // Of the tank one tick earlier, in meters per second

        // How hard the tracks dig into the ground, from 0 to 1: much when the tank starts or turns, nothing when it rolls on.
        float strain = 0.0f;

        // Less than one puff may be due in a tick. What is left over waits here for the next ones.
        std::array<float, SideCount> duePuffs{};
    };

    // Called after MoveTanks(): lets dust rise behind both tracks of every tank. The faster a track runs and the more it digs,
    // the more dust there is: much on sand, less on earth and hardly any on the meadow.
    void ThrowUpDust(entt::registry& registry, const World::GroundMap& ground, float seconds, Core::RandomGenerator& random,
                     PuffCloud& puffs);
}
