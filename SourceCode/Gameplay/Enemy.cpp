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

        // In seconds and radians per second.
        struct LookPace
        {
            float shortestRest = 0.0f;
            float longestRest = 0.0f;
            float turnSpeed = 0.0f; // On average
        };

        void PlanNextLook(LookingAround& look, const LookPace& pace, Core::RandomGenerator& random)
        {
            look.from = look.to;
            look.to = ChooseAngle(look.from, random);
            look.time = 0.0f;
            look.restDuration = random.Generate(pace.shortestRest, pace.longestRest);
            look.turnDuration = glm::abs(look.to - look.from) / pace.turnSpeed;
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
        // Much slower than the turret can turn: nobody is in a hurry.
        constexpr LookPace CalmPace{.shortestRest = 2.5f, .longestRest = 7.0f, .turnSpeed = glm::radians(40.0f)};
        constexpr LookPace SearchPace{.shortestRest = 0.2f, .longestRest = 0.6f, .turnSpeed = glm::radians(110.0f)};
        constexpr float AimDistance = 10.0f; // Only the direction counts

        for (const auto [entity, look, placement, turret] :
             registry.view<LookingAround, const World::Placement, TankTurret>().each())
        {
            // Later the turret goes on from where it points then.
            const EnemySenses* const senses = registry.try_get<EnemySenses>(entity);
            const bool isSearching = senses != nullptr && senses->isSearching;
            if (senses != nullptr && senses->suspiciousPlace.has_value() && !isSearching)
            {
                constexpr float FullTurn = glm::radians(360.0f);
                look = LookingAround{.to = std::remainder(turret.heading - placement.heading, FullTurn)};
                continue;
            }

            // At the start of a level some begin at once, so that they do not all turn at the same time.
            const LookPace& pace = isSearching ? SearchPace : CalmPace;
            if (look.turnDuration == 0.0f)
                PlanNextLook(look,
                             LookPace{.shortestRest = 0.0f, .longestRest = pace.longestRest, .turnSpeed = pace.turnSpeed},
                             random);

            look.time += seconds;
            const float share = glm::smoothstep(0.0f, look.turnDuration, look.time - look.restDuration);
            const float heading = placement.heading + glm::mix(look.from, look.to, share);
            turret.aimPoint = placement.position + glm::vec3(-std::sin(heading), 0.0f, -std::cos(heading)) * AimDistance;

            if (share == 1.0f)
                PlanNextLook(look, pace, random);
        }
    }
}
