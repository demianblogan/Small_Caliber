#include "Gameplay/TankGun.h"

#include "Gameplay/Cover.h"
#include "Gameplay/TankDriving.h"
#include "Gameplay/TankRig.h"
#include "Gameplay/TankTurret.h"
#include "World/Components.h"

#include <glm/geometric.hpp>
#include <glm/vec3.hpp>

#include <algorithm>
#include <cmath>
#include <optional>

namespace SmallCaliber::Gameplay
{
    std::vector<Shot> FireGuns(entt::registry& registry, const Physics::PhysicsWorld& physics, float seconds,
                               FlyingShells& shells)
    {
        constexpr float RecoilTime = 0.45f; // In seconds
        constexpr float Tolerance = 1e-4f;  // The sum of many ticks is not exact

        std::vector<Shot> shots;
        for (const auto [tank, gun, drive, rig, turret, placement, body] :
             registry
                 .view<TankGun, const TankDrive, const TankRig, const TankTurret, const World::Placement,
                       const Physics::BodyHandle>()
                 .each())
        {
            gun.reloadLeft = std::max(gun.reloadLeft - seconds, 0.0f);
            gun.previousRecoil = gun.recoil;
            gun.recoil = std::max(gun.recoil - seconds / RecoilTime, 0.0f);
            if (!gun.isFiring || gun.reloadLeft > Tolerance)
                continue;

            gun.reloadLeft = drive.handling.reloadTime;
            gun.previousRecoil = 1.0f;
            gun.recoil = 1.0f;

            // The heading is 0 when the barrel points to -Z and grows counter-clockwise.
            const glm::vec3 axis = placement.position + glm::vec3(0.0f, rig.muzzleHeight, 0.0f);
            const glm::vec3 direction(-std::sin(turret.heading), 0.0f, -std::cos(turret.heading));
            const float longestWay = gun.shellWay.value_or(rig.muzzleDistance + drive.handling.shellRange);
            Shell shell{.position = axis + direction * rig.muzzleDistance,
                        .direction = direction,
                        .speed = drive.handling.shellSpeed,
                        .range = drive.handling.shellRange,
                        .shooter = body,
                        .passedBodies = FindPassedBodies(physics, body, axis, direction, longestWay)};

            // The barrel reaches into walls and other tanks. Then the shell must not begin behind them.
            if (const std::optional<Physics::Hit> hit = physics.FindHit(axis, shell.position, shell.passedBodies))
            {
                constexpr float Gap = 0.01f; // In meters: so the shell still meets the wall

                shell.position = glm::vec3(hit->position.x, axis.y, hit->position.z) - direction * Gap;
            }
            if (gun.shellWay.has_value())
            {
                constexpr float ShortestRange = 0.1f; // In meters: a barrel may reach farther than the aim

                const float startWay = glm::dot(shell.position - axis, direction);
                shell.range = std::max(*gun.shellWay - startWay, ShortestRange);
            }
            shells.Fire(shell);
            shots.push_back(Shot{.tank = tank, .muzzle = shell.position, .direction = direction});
        }

        return shots;
    }

    float CalculateReloading(const entt::registry& registry, entt::entity tank)
    {
        const float reloadTime = registry.get<TankDrive>(tank).handling.reloadTime;

        return std::clamp(registry.get<TankGun>(tank).reloadLeft / reloadTime, 0.0f, 1.0f);
    }

    float CalculateBarrelShift(float recoil)
    {
        constexpr float Way = 0.42f;       // In meters
        constexpr float JumpShare = 0.12f; // Of the time: on the way back
        constexpr float ReturnPower = 1.6f;

        if (recoil > 1.0f - JumpShare)
            return Way * (1.0f - recoil) / JumpShare;

        return Way * std::pow(recoil / (1.0f - JumpShare), ReturnPower);
    }
}
