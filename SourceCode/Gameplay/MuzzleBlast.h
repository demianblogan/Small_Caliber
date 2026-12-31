#pragma once

#include "Core/Math/RandomGenerator.h"
#include "Gameplay/FlyingGlows.h"
#include "Gameplay/PuffCloud.h"
#include "Gameplay/ShockWaves.h"
#include "Gameplay/TankGun.h"
#include "Gameplay/WaterMotion.h"
#include "World/GroundMap.h"

#include <entt/entity/registry.hpp>

namespace SmallCaliber::Gameplay
{
    // What is seen when a gun fires: a tongue of flame with one to each side, sparks, light on everything around, a haze of
    // smoke, a wave through the air that bends grass and throws up dust or ruffles the water, and the hull that sways back on
    // its springs. The barrel slides back by itself, see TankGun.
    void AddMuzzleBlast(entt::registry& registry, const Shot& shot, const World::GroundMap& ground,
                        Core::RandomGenerator& random, FlyingGlows& glows, PuffCloud& puffs, ShockWaves& waves,
                        WaterMotion& waterMotion);
}
