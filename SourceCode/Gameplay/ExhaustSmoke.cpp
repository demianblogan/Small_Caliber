#include "Gameplay/ExhaustSmoke.h"

#include "Gameplay/TankDriving.h"
#include "Gameplay/TankRig.h"
#include "Gameplay/TrackEffects.h"
#include "World/Components.h"

#include <glm/common.hpp>
#include <glm/vec3.hpp>

#include <algorithm>
#include <cmath>

namespace SmallCaliber::Gameplay
{
    namespace
    {
        // The load is how hard the engine works, from 0 to 1.
        FlyingPuff CreateSmoke(const glm::vec3& place, const glm::vec3& backwards, float load, Core::RandomGenerator& random)
        {
            constexpr float Spread = 0.05f;      // In meters
            constexpr float SpeedSpread = 0.15f; // In meters per second

            const glm::vec3 offset(random.Generate(-Spread, Spread), 0.0f, random.Generate(-Spread, Spread));
            const glm::vec3 drift(random.Generate(-SpeedSpread, SpeedSpread), random.Generate(0.5f, 1.0f),
                                  random.Generate(-SpeedSpread, SpeedSpread));
            const float brightness = glm::mix(0.30f, 0.05f, load);

            return FlyingPuff{
                .position = place + offset,
                .velocity = backwards * random.Generate(0.8f, 1.6f) + drift,
                .startRadius = 0.15f,
                .endRadius = glm::mix(0.50f, 0.85f, load),
                .lifeTime = random.Generate(0.9f, 1.5f),
                .color = glm::vec3(brightness, brightness, brightness * 1.04f),
                .opacity = glm::mix(0.32f, 0.62f, load),
                .seed = random.Generate(0.0f, 1.0f),
            };
        }
    }

    void AddExhaustSmoke(entt::registry& registry, float seconds, Core::RandomGenerator& random, PuffCloud& puffs)
    {
        // In puffs per second.
        constexpr float IdleRate = 7.0f;
        constexpr float SpeedRate = 9.0f;
        constexpr float LoadRate = 22.0f;

        const auto tanks =
            registry.view<ExhaustSmoke, const TrackEffects, const TankRig, const TankDrive, const World::Placement>();
        for (const auto [entity, smoke, effects, rig, drive, placement] : tanks.each())
        {
            // At the heading 0 the tank points to -Z.
            const glm::vec3 backwards(std::sin(placement.heading), 0.0f, std::cos(placement.heading));
            const glm::vec3 right(backwards.z, 0.0f, -backwards.x);
            const glm::vec3 place =
                placement.position + right * rig.exhaust.x + glm::vec3(0.0f, rig.exhaust.y, 0.0f) + backwards * rig.exhaust.z;

            const float speedShare = std::min(std::abs(drive.speed) / drive.handling.maxSpeed, 1.0f);
            const float rate = IdleRate + SpeedRate * speedShare + LoadRate * effects.strain;
            for (int count = smoke.puffs.Release(rate, seconds); count > 0; --count)
                puffs.Add(CreateSmoke(place, backwards, effects.strain, random));
        }
    }
}
