#include "Gameplay/TankGun.h"

#include "Gameplay/TankDriving.h"
#include "Gameplay/TankRig.h"
#include "Gameplay/TankTurret.h"
#include "World/Components.h"

#include <glm/vec3.hpp>

#include <algorithm>
#include <cmath>
#include <optional>

namespace SmallCaliber::Gameplay
{
    void FireGuns(entt::registry& registry, const Physics::PhysicsWorld& physics, float seconds, FlyingShells& shells)
    {
        constexpr float Tolerance = 1e-4f; // The sum of many ticks is not exact

        for (const auto [tank, gun, drive, rig, turret, placement, body] :
             registry
                 .view<TankGun, const TankDrive, const TankRig, const TankTurret, const World::Placement,
                       const Physics::BodyHandle>()
                 .each())
        {
            gun.reloadLeft = std::max(gun.reloadLeft - seconds, 0.0f);
            if (!gun.isFiring || gun.reloadLeft > Tolerance)
                continue;

            gun.reloadLeft = drive.handling.reloadTime;

            // The heading is 0 when the barrel points to -Z and grows counter-clockwise.
            const glm::vec3 axis = placement.position + glm::vec3(0.0f, rig.muzzleHeight, 0.0f);
            const glm::vec3 direction(-std::sin(turret.heading), 0.0f, -std::cos(turret.heading));
            Shell shell{.position = axis + direction * rig.muzzleDistance,
                        .direction = direction,
                        .speed = drive.handling.shellSpeed,
                        .range = drive.handling.shellRange,
                        .shooter = body};

            // The barrel reaches into walls and other tanks. Then the shell must not begin behind them.
            if (const std::optional<glm::vec3> hit = physics.FindHit(axis, shell.position, body))
            {
                shell.position = glm::vec3(hit->x, axis.y, hit->z);
                shell.range = 0.0f;
            }
            shells.Fire(shell);
        }
    }

    float CalculateReloading(const entt::registry& registry, entt::entity tank)
    {
        const float reloadTime = registry.get<TankDrive>(tank).handling.reloadTime;

        return std::clamp(registry.get<TankGun>(tank).reloadLeft / reloadTime, 0.0f, 1.0f);
    }
}
