#pragma once

#include "Physics/PhysicsWorld.h"

#include <entt/entity/registry.hpp>

namespace SmallCaliber::Gameplay
{
    // A component of players and enemies. On a player it says that a shell would hit an enemy if the gun fired now, on an
    // enemy that it would be hit. It means a place that stands still: who drives may still get away from the shell. The share
    // goes from 0 to 1 and back in a moment, for the picture.
    struct TargetLock
    {
        // After the last two ticks.
        float previousShare = 0.0f;
        float share = 0.0f;
    };

    // One tick. Called after the turrets and the guns of the players have their orders.
    void UpdateTargetLocks(entt::registry& registry, const Physics::PhysicsWorld& physics, float seconds);

    // 0 if the tank has no lock.
    [[nodiscard]] float GetLockShare(const entt::registry& registry, entt::entity tank, float interpolationFactor);
}
