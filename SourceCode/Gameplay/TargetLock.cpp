#include "Gameplay/TargetLock.h"

#include "Gameplay/Cover.h"
#include "Gameplay/Enemy.h"
#include "Gameplay/Player.h"
#include "Gameplay/Solid.h"
#include "Gameplay/TankDriving.h"
#include "Gameplay/TankGun.h"
#include "Gameplay/TankRig.h"
#include "Gameplay/TankTurret.h"
#include "World/Components.h"

#include <glm/common.hpp>
#include <glm/vec3.hpp>

#include <algorithm>
#include <cmath>
#include <optional>
#include <vector>

namespace SmallCaliber::Gameplay
{
    void UpdateTargetLocks(entt::registry& registry, const Physics::PhysicsWorld& physics, float seconds)
    {
        constexpr float ChangeTime = 0.12f; // In seconds

        std::vector<entt::entity> locked; // The players and their targets
        for (const auto [tank, player, gun, drive, rig, turret, placement, body] :
             registry
                 .view<const Player, const TankGun, const TankDrive, const TankRig, const TankTurret, const World::Placement,
                       const Physics::BodyHandle>()
                 .each())
        {
            // The same way that the shell takes, see FireGuns(). The heading is 0 when the barrel points to -Z.
            const glm::vec3 axis = placement.position + glm::vec3(0.0f, rig.muzzleHeight, 0.0f);
            const glm::vec3 direction(-std::sin(turret.heading), 0.0f, -std::cos(turret.heading));
            const float way = gun.shellWay.value_or(drive.handling.shellRange);
            const std::optional<Physics::Hit> hit =
                physics.FindHit(axis, axis + direction * way, FindPassedBodies(physics, body, axis, direction, way));
            if (!hit.has_value())
                continue;

            const entt::entity target = FindSolid(registry, hit->body);
            if (target != entt::null && registry.all_of<Enemy>(target))
                locked.insert(locked.end(), {tank, target});
        }

        for (const entt::entity tank : locked)
            static_cast<void>(registry.get_or_emplace<TargetLock>(tank));
        for (const auto [tank, lock] : registry.view<TargetLock>().each())
        {
            const float step = seconds / ChangeTime;
            lock.previousShare = lock.share;
            lock.share = std::clamp(lock.share + (std::ranges::contains(locked, tank) ? step : -step), 0.0f, 1.0f);
        }
    }

    float GetLockShare(const entt::registry& registry, entt::entity tank, float interpolationFactor)
    {
        const TargetLock* const lock = registry.try_get<TargetLock>(tank);

        return lock != nullptr ? glm::mix(lock->previousShare, lock->share, interpolationFactor) : 0.0f;
    }
}
