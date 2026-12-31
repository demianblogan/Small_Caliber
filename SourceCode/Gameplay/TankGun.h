#pragma once

#include "Gameplay/FlyingShells.h"
#include "Physics/PhysicsWorld.h"

#include <entt/entity/registry.hpp>

namespace SmallCaliber::Gameplay
{
    // A component of every tank that can fire. As with TankDrive, it does not matter who gives the order.
    struct TankGun
    {
        bool isFiring = false; // The order: a shell as soon as the gun is loaded, again and again

        // Until the gun is loaded, in seconds.
        float reloadLeft = 0.0f;
    };

    // One tick: loads the guns and fires those that have the order. The numbers are those of TankHandling. Called after the
    // turrets have turned, so that a shell leaves the barrel where the player sees it.
    void FireGuns(entt::registry& registry, const Physics::PhysicsWorld& physics, float seconds, FlyingShells& shells);

    // From 1 right after a shot to 0 when the gun is loaded.
    [[nodiscard]] float CalculateReloading(const entt::registry& registry, entt::entity tank);
}
