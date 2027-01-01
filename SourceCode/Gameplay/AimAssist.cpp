#include "Gameplay/AimAssist.h"

#include "Core/Math/Angle.h"
#include "Gameplay/Enemy.h"
#include "Gameplay/TankDriving.h"
#include "World/Components.h"

#include <glm/geometric.hpp>
#include <glm/trigonometric.hpp>

#include <algorithm>
#include <cmath>
#include <vector>

namespace SmallCaliber::Gameplay
{
    namespace
    {
        // What the player may aim at: every direction from the enemy to the place where a shell would meet it.
        struct Target
        {
            float turn = 0.0f;      // To the middle, from the direction of the stick, in radians
            float halfWidth = 0.0f; // 0 for an enemy that stands still
            float distance = 0.0f;
        };

        // How far the direction is from the nearest one of the target.
        float CalculateMiss(const Target& target)
        {
            return std::max(std::abs(target.turn) - target.halfWidth, 0.0f);
        }

        // The angle between two targets, below 0 if they overlap.
        float CalculateGap(const Target& first, const Target& second)
        {
            return std::abs(Core::CalculateTurn(first.turn, second.turn)) - first.halfWidth - second.halfWidth;
        }

        // Every enemy that can be hit, the nearest one first.
        std::vector<Target> FindTargets(const entt::registry& registry, const Physics::PhysicsWorld& physics,
                                        entt::entity shooter, const glm::vec3& direction, float longestWay)
        {
            const glm::vec3 position = registry.get<World::Placement>(shooter).position;
            const float heading = std::atan2(-direction.x, -direction.z);
            const TankDrive* const drive = registry.try_get<TankDrive>(shooter);
            const float shellSpeed = (drive != nullptr ? drive->handling : TankHandling{}).shellSpeed;

            std::vector<Target> targets;
            for (const auto [tank, enemy, placement] : registry.view<const Enemy, const World::Placement>().each())
            {
                const glm::vec3 way(placement.position.x - position.x, 0.0f, placement.position.z - position.z);
                const float distance = glm::length(way);
                if (distance >= longestWay || !physics.IsSightFree(position, placement.position))
                    continue;

                const TankDrive* const enemyDrive = registry.try_get<TankDrive>(tank);
                const float speed = enemyDrive != nullptr ? enemyDrive->speed : 0.0f;
                const glm::vec3 front(-std::sin(placement.heading), 0.0f, -std::cos(placement.heading));
                const glm::vec3 wayToMeeting = way + front * (speed * distance / shellSpeed);

                const float turn = Core::CalculateTurn(heading, std::atan2(-way.x, -way.z));
                const float halfLead =
                    Core::CalculateTurn(heading + turn, std::atan2(-wayToMeeting.x, -wayToMeeting.z)) * 0.5f;
                targets.push_back(Target{.turn = Core::CalculateTurn(0.0f, turn + halfLead),
                                         .halfWidth = std::abs(halfLead),
                                         .distance = distance});
            }
            std::ranges::sort(targets, {}, &Target::distance);

            return targets;
        }

        // Of those in nearly the same direction only the nearest one counts: it stands in front of the others, and between two
        // so close together the aim would jump.
        std::vector<Target> KeepNearest(const std::vector<Target>& targets)
        {
            constexpr float SameDirection = glm::radians(4.0f);

            std::vector<Target> nearestTargets;
            for (const Target& target : targets)
                if (std::ranges::none_of(nearestTargets,
                                         [&](const Target& nearer) { return CalculateGap(nearer, target) < SameDirection; }))
                    nearestTargets.push_back(target);

            return nearestTargets;
        }
    }

    glm::vec3 AssistAim(const entt::registry& registry, const Physics::PhysicsWorld& physics, entt::entity tank,
                        const glm::vec3& direction, float longestWay)
    {
        constexpr float ReachInMeters = 3.0f; // From the middle of the enemy: about 1.5 m beside its hull
        constexpr float MaxReach = glm::radians(15.0f);
        constexpr float Strength = 0.85f; // At 1 the aim would stand still on the enemy
        constexpr float FadingWay = 2.0f; // Before the longest way, in meters

        const std::vector<Target> targets = KeepNearest(FindTargets(registry, physics, tank, direction, longestWay));
        const auto nearest = std::ranges::min_element(targets, {}, CalculateMiss);
        if (nearest == targets.end())
            return direction;

        // Between two enemies each one has its own half, so the aim does not jump from one to the other.
        float reach = std::min(std::atan2(ReachInMeters, nearest->distance), MaxReach);
        for (const Target& target : targets)
            if (&target != &*nearest)
                reach = std::min(reach, CalculateGap(*nearest, target) * 0.5f);

        const float miss = CalculateMiss(*nearest);
        const float share = miss / reach;
        if (share >= 1.0f)
            return direction;

        // The square is flat at the enemy, where the aim gets slow, and fits to the rest at the edge.
        const float strength = Strength * std::min((longestWay - nearest->distance) / FadingWay, 1.0f);
        const float turn = std::copysign(miss * strength * (1.0f - share), nearest->turn);
        const float heading = std::atan2(-direction.x, -direction.z) + turn;

        return glm::vec3(-std::sin(heading), 0.0f, -std::cos(heading));
    }

    bool IsEnemyAhead(const entt::registry& registry, const Physics::PhysicsWorld& physics, entt::entity tank,
                      const glm::vec3& direction, float longestWay)
    {
        constexpr float ReachInMeters = 4.0f; // From the middle of the enemy: also a shot that misses it was meant for it

        return std::ranges::any_of(FindTargets(registry, physics, tank, direction, longestWay), [](const Target& target)
                                   { return CalculateMiss(target) < std::atan2(ReachInMeters, target.distance); });
    }
}
