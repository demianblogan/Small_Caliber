#pragma once

#include "Core/Math/RandomGenerator.h"
#include "Gameplay/Emitter.h"
#include "Gameplay/FlyingDebris.h"
#include "Gameplay/PuffCloud.h"
#include "Gameplay/TankRig.h"
#include "World/GroundMap.h"

#include <entt/entity/registry.hpp>
#include <glm/vec3.hpp>

#include <array>

namespace SmallCaliber::Gameplay
{
    // A component of a tank whose tracks throw up dust, clods and grass.
    struct TrackEffects
    {
        float previousSpeed = 0.0f; // Of the tank one tick earlier, in meters per second

        // How hard the tracks dig into the ground, from 0 to 1: much when the tank starts or turns, nothing when it rolls on.
        // Tracks that hardly move hardly dig, even if the player presses the key again and again.
        float strain = 0.0f;

        std::array<Emitter, SideCount> puffs;
        std::array<Emitter, SideCount> clods;
        std::array<Emitter, SideCount> shreds;
    };

    // The dust of a kind of ground.
    struct DustKind
    {
        float amount = 0.0f; // 1 for the ground with the most dust
        float opacity = 0.0f;
        glm::vec3 color{0.0f}; // In linear numbers
    };

    // At the edge of a road the kinds go over into each other, like the ground itself.
    [[nodiscard]] DustKind GetDust(const World::GroundShares& ground);

    // Called after MoveTanks(): throws up what lies under both tracks of every tank, the more, the faster a track runs and the
    // more it digs. Dust rises mostly from sand, less from earth and hardly from the meadow. Clods fly everywhere, but the
    // roots of the grass hold some of them back. Torn blades come only from the meadow.
    void AddTrackEffects(entt::registry& registry, const World::GroundMap& ground, float seconds,
                         Core::RandomGenerator& random, PuffCloud& puffs, FlyingDebris& debris);
}
