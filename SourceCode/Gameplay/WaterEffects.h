#pragma once

#include "Core/Math/RandomGenerator.h"
#include "Gameplay/Emitter.h"
#include "Gameplay/FlyingDebris.h"
#include "Gameplay/PuffCloud.h"
#include "Gameplay/SurfaceMarks.h"
#include "Gameplay/TankRig.h"
#include "Gameplay/WaterMotion.h"
#include "World/GroundMap.h"

#include <entt/entity/registry.hpp>

#include <array>

namespace SmallCaliber::Gameplay
{
    // A component of a tank that splashes through water and is wet for a while afterwards.
    struct WaterEffects
    {
        struct Track
        {
            Emitter drops;
            Emitter mist;
            Emitter bowFoam;
            Emitter wakeFoam;
            bool isFrontInWater = false; // The end that goes first

            // How many meters the track can still make the ground wet, and how far it has run since the last print.
            float wetWay = 0.0f;
            float wayOfPrint = 0.0f;
        };

        std::array<Track, SideCount> tracks;
        Emitter hullFoam;
        Emitter drips;
        float wetness = 0.0f; // 1 in the water, 0 when nothing runs off the hull any more
    };

    // How wet a track is, from 0 to 1. A wet one raises no dust.
    [[nodiscard]] float GetWetness(const WaterEffects::Track& track) noexcept;

    // Called after PutTanksOnGround(). A tank that drives into water splashes, the more, the faster it is. In the water it
    // pushes the surface up in front of it and leaves a hollow behind it, throws up drops and leaves foam, which the current
    // carries away; when it stands, the water runs up against it. When it has come out, water runs off its hull, and its
    // tracks leave wet prints that dry.
    void AddWaterEffects(entt::registry& registry, const World::GroundMap& ground, float seconds,
                         Core::RandomGenerator& random, PuffCloud& puffs, FlyingDebris& debris, SurfaceMarks& marks,
                         WaterMotion& waterMotion);
}
