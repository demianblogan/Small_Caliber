#pragma once

#include "Gameplay/TankRig.h"
#include "World/Components.h"
#include "World/GroundMap.h"

#include <entt/entity/registry.hpp>

namespace SmallCaliber::Gameplay
{
    // Called after MoveTanks(): both tracks of every tank with a World::Stance follow the ground. In the bed of a brook the
    // tank stands lower, on a bridge higher, and on the slopes it leans. In water it drives a little slower, see TankDrive.
    void PutTanksOnGround(entt::registry& registry, const World::GroundMap& ground);

    // How a tank stands there on its tracks.
    [[nodiscard]] World::Lean CalculateTankLean(const TankRig& rig, const World::Placement& placement,
                                                const World::GroundMap& ground);
}
