#pragma once

#include "Gameplay/FlyingShells.h"
#include "Physics/PhysicsWorld.h"

#include <entt/entity/registry.hpp>
#include <glm/vec3.hpp>

#include <optional>
#include <vector>

namespace SmallCaliber::Gameplay
{
    // A component of every tank that can fire. As with TankDrive, it does not matter who gives the order.
    struct TankGun
    {
        bool isFiring = false; // The order: a shell as soon as the gun is loaded, again and again

        // The order: how far from the axis of the turret a shell reaches the ground if it hits nothing. Empty for the whole
        // range of the shell.
        std::optional<float> shellWay;

        // Until the gun is loaded, in seconds.
        float reloadLeft = 0.0f;

        // How the barrel slides back after a shot: 1 at the shot, 0 when it is at its place again. After the last two ticks.
        float previousRecoil = 0.0f;
        float recoil = 0.0f;
    };

    // A gun has fired in this tick.
    struct Shot
    {
        entt::entity tank = entt::null;
        glm::vec3 muzzle{0.0f};
        glm::vec3 direction{0.0f, 0.0f, -1.0f}; // Along the ground, with the length 1
    };

    // One tick: loads the guns and fires those that have the order. The numbers are those of TankHandling. Called after the
    // turrets have turned, so that a shell leaves the barrel where the player sees it. Returns the shots, for everything that
    // is seen of them.
    [[nodiscard]] std::vector<Shot> FireGuns(entt::registry& registry, const Physics::PhysicsWorld& physics, float seconds,
                                             FlyingShells& shells);

    // From 1 right after a shot to 0 when the gun is loaded.
    [[nodiscard]] float CalculateReloading(const entt::registry& registry, entt::entity tank);

    // How far the barrel is behind its place, in meters: it jumps back and slides slowly forward again. Takes the recoil of
    // the TankGun.
    [[nodiscard]] float CalculateBarrelShift(float recoil);
}
