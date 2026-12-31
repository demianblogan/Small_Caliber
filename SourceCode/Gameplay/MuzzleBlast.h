#pragma once

#include "Core/Math/RandomGenerator.h"
#include "Gameplay/FlyingGlows.h"
#include "Gameplay/PuffCloud.h"
#include "Gameplay/TankGun.h"

#include <entt/entity/registry.hpp>

namespace SmallCaliber::Gameplay
{
    // What is seen when a gun fires: a tongue of flame with one to each side, sparks, light on everything around, a haze of
    // smoke, and the hull that sways back on its springs. The barrel slides back by itself, see TankGun.
    void AddMuzzleBlast(entt::registry& registry, const Shot& shot, Core::RandomGenerator& random, FlyingGlows& glows,
                        PuffCloud& puffs);
}
