#include "Gameplay/EnemySenses.h"

#include "Gameplay/Player.h"
#include "Gameplay/TankTurret.h"
#include "World/Components.h"

#include <glm/geometric.hpp>
#include <glm/vec2.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>

namespace SmallCaliber::Gameplay
{
    namespace
    {
        constexpr float AttentionTime = 4.0f; // In seconds

        glm::vec2 GetFlat(const glm::vec3& place)
        {
            return glm::vec2(place.x, place.z);
        }

        // The middle of a tank or one of its sides is enough: behind the trunk of a tree nobody can hide a whole tank.
        bool IsInSight(const Physics::PhysicsWorld& physics, const glm::vec3& eye, const glm::vec3& target)
        {
            constexpr float HalfWidth = 1.1f; // Of a tank, in meters

            const glm::vec3 way = target - eye;
            const glm::vec3 side = glm::normalize(glm::vec3(-way.z, 0.0f, way.x)) * HalfWidth;

            return std::ranges::any_of(std::array{0.0f, 1.0f, -1.0f},
                                       [&](float share) { return physics.IsSightFree(eye, target + side * share); });
        }

        void NoticeNoise(EnemySenses& senses, const glm::vec3& place)
        {
            senses.suspiciousPlace = place;
            senses.attentionLeft = AttentionTime;
            senses.isSearching = false;
        }

        bool IsNoticed(const EnemySenses& senses, const Physics::PhysicsWorld& physics, const glm::vec3& eye, float heading,
                       const glm::vec3& target)
        {
            // Who is noticed has to get a little farther away, or a tank at the edge would be noticed and lost all the time.
            constexpr float LosingShare = 1.1f;
            const float reach = senses.isPlayerNoticed ? LosingShare : 1.0f;

            const glm::vec2 way = GetFlat(target) - GetFlat(eye);
            const float distance = glm::length(way);
            if (distance <= senses.ranges.engineRadius * reach)
                return true;
            if (distance > senses.ranges.sightRadius * reach)
                return false;

            // The heading is 0 when the barrel points to -Z and grows counter-clockwise.
            const glm::vec2 forward(-std::sin(heading), -std::cos(heading));
            if (glm::dot(way / distance, forward) < std::cos(senses.ranges.sightAngle * 0.5f))
                return false;

            return IsInSight(physics, eye, target);
        }
    }

    void NoticePlayers(entt::registry& registry, const Physics::PhysicsWorld& physics, float seconds)
    {
        const auto players = registry.view<const Player, const World::Placement>();
        for (const auto [enemy, senses, placement, turret] :
             registry.view<EnemySenses, const World::Placement, TankTurret>().each())
        {
            // Of several players, the nearest one.
            std::optional<glm::vec3> noticedPlace;
            float shortestDistance = std::numeric_limits<float>::max();
            for (const auto [player, number, playerPlacement] : players.each())
            {
                const float distance = glm::distance(GetFlat(placement.position), GetFlat(playerPlacement.position));
                if (distance < shortestDistance &&
                    IsNoticed(senses, physics, placement.position, turret.heading, playerPlacement.position))
                {
                    noticedPlace = playerPlacement.position;
                    shortestDistance = distance;
                }
            }

            senses.isPlayerNoticed = noticedPlace.has_value();
            if (senses.isPlayerNoticed)
            {
                senses.isPlayerKnown = true;
                senses.isSearching = false;
                senses.suspiciousPlace = noticedPlace;
                senses.attentionLeft = AttentionTime;
            }
            else
            {
                senses.attentionLeft = std::max(senses.attentionLeft - seconds, 0.0f);
                if (senses.attentionLeft == 0.0f)
                {
                    senses.suspiciousPlace.reset();
                    senses.isPlayerKnown = false;
                    senses.isSearching = false;
                }
            }

            if (senses.suspiciousPlace.has_value() && !senses.isSearching)
                turret.aimPoint = senses.suspiciousPlace;
        }
    }

    void HearShot(entt::registry& registry, const glm::vec3& place)
    {
        for (const auto [enemy, senses, placement] : registry.view<EnemySenses, const World::Placement>().each())
        {
            const float distance = glm::distance(GetFlat(placement.position), GetFlat(place));
            if (senses.isPlayerNoticed || distance > senses.ranges.shotRadius)
                continue;

            NoticeNoise(senses, place);
        }
    }

    void HearExplosion(entt::registry& registry, const ShellHit& hit)
    {
        for (const auto [player, number, body, playerPlacement] :
             registry.view<const Player, const Physics::BodyHandle, const World::Placement>().each())
        {
            if (body != hit.shooter)
                continue;

            for (const auto [enemy, senses, placement] : registry.view<EnemySenses, const World::Placement>().each())
            {
                const glm::vec2 place = GetFlat(placement.position);
                const bool hasHeardShot = glm::distance(place, GetFlat(playerPlacement.position)) <= senses.ranges.shotRadius;
                const bool isInReach = glm::distance(place, GetFlat(hit.position)) <= senses.ranges.shotRadius;
                if (isInReach && !hasHeardShot && !senses.isPlayerKnown)
                    NoticeNoise(senses, glm::vec3(hit.position.x, 0.0f, hit.position.z));
            }
        }
    }

    void FeelHit(entt::registry& registry, const ShellHit& hit)
    {
        for (const auto [player, number, body, placement] :
             registry.view<const Player, const Physics::BodyHandle, const World::Placement>().each())
        {
            if (body != hit.shooter)
                continue;

            for (const auto [enemy, senses, enemyBody] : registry.view<EnemySenses, const Physics::BodyHandle>().each())
                if (enemyBody == hit.body)
                {
                    senses.isPlayerKnown = true;
                    NoticeNoise(senses, placement.position);
                }
        }
    }

    void ForgetPlayers(entt::registry& registry)
    {
        for (const auto [enemy, senses] : registry.view<EnemySenses>().each())
            senses = EnemySenses{.ranges = senses.ranges};
    }
}
