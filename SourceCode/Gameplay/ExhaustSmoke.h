#pragma once

#include "Core/Math/RandomGenerator.h"
#include "Gameplay/Emitter.h"
#include "Gameplay/PuffCloud.h"

#include <entt/entity/registry.hpp>

namespace SmallCaliber::Gameplay
{
    // A component of a tank whose engine smokes.
    struct ExhaustSmoke
    {
        Emitter puffs;
    };

    // Called after AddTrackEffects(), which finds out how hard the tank works. A standing tank gives a thin haze; when it
    // starts or turns, the smoke becomes thick and dark.
    void AddExhaustSmoke(entt::registry& registry, float seconds, Core::RandomGenerator& random, PuffCloud& puffs);
}
