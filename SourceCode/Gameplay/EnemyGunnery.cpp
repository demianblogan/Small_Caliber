#include "Gameplay/EnemyGunnery.h"

#include "Gameplay/Enemy.h"
#include "Gameplay/EnemySenses.h"
#include "Gameplay/TankDriving.h"
#include "Gameplay/TankGun.h"
#include "Gameplay/TankRig.h"
#include "Gameplay/TankTurret.h"
#include "Gameplay/TankWreck.h"
#include "World/Components.h"

#include <glm/common.hpp>
#include <glm/geometric.hpp>
#include <glm/mat4x4.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

#include <algorithm>
#include <cmath>

namespace SmallCaliber::Gameplay
{
    namespace
    {
        // A shell that misses explodes this far behind the place, where the player notices it. In meters.
        constexpr float WayBehindPlayer = 3.0f;

        glm::vec2 GetFlat(const glm::vec3& place)
        {
            return glm::vec2(place.x, place.z);
        }

        float CalculateDistanceToLine(glm::vec2 from, glm::vec2 to, glm::vec2 place)
        {
            const glm::vec2 way = to - from;
            const float share = glm::clamp(glm::dot(place - from, way) / glm::dot(way, way), 0.0f, 1.0f);

            return glm::distance(from + way * share, place);
        }

        // The crew sees over a wreck, but its shells do not get through.
        bool IsWreckInTheWay(const entt::registry& registry, glm::vec2 from, glm::vec2 to)
        {
            constexpr float NeededGap = 1.8f; // From the middle of the wreck, in meters

            for (const auto [wreck, state, placement] : registry.view<const TankWreck, const World::Placement>().each())
                if (!state.isSinking && CalculateDistanceToLine(from, to, GetFlat(placement.position)) < NeededGap)
                    return true;

            return false;
        }

        // Also if it is only close to the line: it may be driving.
        bool IsFriendInTheWay(const entt::registry& registry, entt::entity shooter, glm::vec2 from, glm::vec2 to)
        {
            constexpr float NeededGap = 2.0f; // From the middle of a tank, in meters

            for (const auto [other, enemy, placement] : registry.view<const Enemy, const World::Placement>().each())
            {
                if (other == shooter)
                    continue;

                if (CalculateDistanceToLine(from, to, GetFlat(placement.position)) < NeededGap)
                    return true;
            }

            return false;
        }
    }

    void LetSeenEnemiesFire(entt::registry& registry, const Renderer::Camera& camera, float aspectRatio)
    {
        const glm::mat4 matrix = Renderer::CalculateViewProjection(camera, aspectRatio);
        for (const auto [tank, gunner, placement] : registry.view<EnemyGunner, const World::Placement>().each())
        {
            const glm::vec4 place = matrix * glm::vec4(placement.position, 1.0f);
            if (std::max(std::abs(place.x), std::abs(place.y)) <= place.w)
                gunner.mayFire = true;
        }
    }

    void LetEnemiesFireBack(entt::registry& registry, const glm::vec3& place)
    {
        for (const auto [tank, gunner, senses, placement] :
             registry.view<EnemyGunner, const EnemySenses, const World::Placement>().each())
            if (glm::distance(GetFlat(placement.position), GetFlat(place)) <= senses.ranges.shotRadius)
                gunner.mayFire = true;
    }

    bool IsFireLineFree(const entt::registry& registry, const Physics::PhysicsWorld& physics, entt::entity shooter,
                        glm::vec2 place, glm::vec2 target)
    {
        const float distance = glm::distance(place, target);
        if (distance == 0.0f)
            return true;

        const glm::vec2 end = place + (target - place) * ((distance + WayBehindPlayer) / distance);

        return physics.IsSightFree(glm::vec3(place.x, 0.0f, place.y), glm::vec3(target.x, 0.0f, target.y)) &&
               !IsWreckInTheWay(registry, place, target) && !IsFriendInTheWay(registry, shooter, place, end);
    }

    void OrderEnemyFire(entt::registry& registry, const Physics::PhysicsWorld& physics, float seconds)
    {
        constexpr float ReactionTime = 0.5f; // In seconds
        constexpr float LargestMiss = 0.4f;  // How far beside the middle of the player the barrel may point, in meters

        for (const auto [tank, enemy, gunner, senses, gun, drive, rig, turret, placement] :
             registry
                 .view<const Enemy, EnemyGunner, const EnemySenses, TankGun, const TankDrive, const TankRig, const TankTurret,
                       const World::Placement>()
                 .each())
        {
            gun.isFiring = false;
            if (!senses.suspiciousPlace.has_value())
                gunner = EnemyGunner{};
            if (!senses.isPlayerNoticed || (enemy.kind == EnemyKind::Scout && !gunner.mayFire))
                continue;

            gunner.timeWithPlayer += seconds;
            if (gunner.timeWithPlayer < ReactionTime)
                continue;

            const glm::vec2 place = GetFlat(placement.position);
            const glm::vec2 target = GetFlat(*senses.suspiciousPlace);
            const glm::vec2 way = target - place;
            const float distance = glm::length(way);
            const float longestWay = rig.muzzleDistance + drive.handling.shellRange;
            if (distance > longestWay)
                continue;

            // The heading is 0 when the barrel points to -Z and grows counter-clockwise.
            const glm::vec2 barrel(-std::sin(turret.heading), -std::cos(turret.heading));
            const bool isAimed = glm::dot(way, barrel) > 0.0f && glm::abs(way.x * barrel.y - way.y * barrel.x) <= LargestMiss;
            if (!isAimed)
                continue;

            // A fence does not stop the crew: the next shell gets through.
            if (!IsFireLineFree(registry, physics, tank, place, target))
                continue;

            gun.isFiring = true;
            gun.shellWay = std::min(distance + WayBehindPlayer, longestWay);
        }
    }
}
