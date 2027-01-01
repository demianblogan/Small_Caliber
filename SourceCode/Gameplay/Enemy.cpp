#include "Gameplay/Enemy.h"

#include "Gameplay/EnemySenses.h"
#include "Gameplay/TankTurret.h"
#include "World/Components.h"

#include <glm/common.hpp>
#include <glm/trigonometric.hpp>
#include <glm/vec3.hpp>

#include <cassert>
#include <cmath>
#include <utility>

namespace SmallCaliber::Gameplay
{
    namespace
    {
        // Another angle than before, or the turret would seem to stand still for too long. Behind the tank nobody looks: its
        // front shows where the player is expected.
        float ChooseAngle(float current, Core::RandomGenerator& random)
        {
            constexpr float Widest = glm::radians(110.0f);
            constexpr float SmallestTurn = glm::radians(35.0f);

            // After a noise behind the tank, the turret may still point there.
            const float before = glm::clamp(current, -Widest, Widest);
            const float lowerEnd = glm::max(before - SmallestTurn, -Widest);
            const float upperStart = glm::min(before + SmallestTurn, Widest);
            const float below = lowerEnd + Widest;
            const float above = Widest - upperStart;
            const float chosen = random.Generate(0.0f, below + above);

            return chosen < below ? -Widest + chosen : upperStart + (chosen - below);
        }

        // Much slower than the turret can turn: nobody is in a hurry.
        void PlanNextLook(LookingAround& look, float shortestRest, Core::RandomGenerator& random)
        {
            constexpr float LongestRest = 7.0f;
            constexpr float TurnSpeed = glm::radians(40.0f); // On average, in radians per second

            look.from = look.to;
            look.to = ChooseAngle(look.from, random);
            look.time = 0.0f;
            look.restDuration = random.Generate(shortestRest, LongestRest);
            look.turnDuration = glm::abs(look.to - look.from) / TurnSpeed;
        }
    }

    void SetEnemyHandling(entt::registry& registry, std::span<const TankHandling> handlings)
    {
        for (const auto [entity, enemy, drive] : registry.view<const Enemy, TankDrive>().each())
        {
            assert(std::to_underlying(enemy.kind) < handlings.size());
            drive.handling = handlings[std::to_underlying(enemy.kind)];
        }
    }

    void SetEnemyRanges(entt::registry& registry, std::span<const EnemyRanges> ranges, const SenseConditions& conditions)
    {
        for (const auto [entity, enemy, senses] : registry.view<const Enemy, EnemySenses>().each())
        {
            assert(std::to_underlying(enemy.kind) < ranges.size());
            const EnemyRanges& usual = ranges[std::to_underlying(enemy.kind)];
            senses.ranges = ApplyConditions(enemy.ownRanges.value_or(usual), conditions);
        }
    }

    void LookAround(entt::registry& registry, float seconds, Core::RandomGenerator& random)
    {
        constexpr float ShortestRest = 2.5f;
        constexpr float AimDistance = 10.0f; // Only the direction counts

        for (const auto [entity, look, placement, turret] :
             registry.view<LookingAround, const World::Placement, TankTurret>().each())
        {
            // Later the turret goes on from where it points then.
            const EnemySenses* const senses = registry.try_get<EnemySenses>(entity);
            if (senses != nullptr && senses->suspiciousPlace.has_value())
            {
                constexpr float FullTurn = glm::radians(360.0f);
                look = LookingAround{.to = std::remainder(turret.heading - placement.heading, FullTurn)};
                continue;
            }

            // At the start of a level some begin at once, so that they do not all turn at the same time.
            if (look.turnDuration == 0.0f)
                PlanNextLook(look, 0.0f, random);

            look.time += seconds;
            const float share = glm::smoothstep(0.0f, look.turnDuration, look.time - look.restDuration);
            const float heading = placement.heading + glm::mix(look.from, look.to, share);
            turret.aimPoint = placement.position + glm::vec3(-std::sin(heading), 0.0f, -std::cos(heading)) * AimDistance;

            if (share == 1.0f)
                PlanNextLook(look, ShortestRest, random);
        }
    }
}
