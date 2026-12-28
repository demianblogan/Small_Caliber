#include "Gameplay/TrackDust.h"

#include "Gameplay/TankDriving.h"
#include "World/Components.h"

#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

#include <algorithm>
#include <cmath>
#include <cstddef>

namespace SmallCaliber::Gameplay
{
    namespace
    {
        // What one kind of ground gives.
        struct DustKind
        {
            float amount = 0.0f; // 1 for the ground with the most dust
            float opacity = 0.0f;
            glm::vec3 color{0.0f}; // In linear numbers
        };

        constexpr DustKind SandDust{.amount = 1.0f, .opacity = 0.88f, .color = {0.62f, 0.47f, 0.26f}};
        constexpr DustKind DirtDust{.amount = 0.8f, .opacity = 0.88f, .color = {0.40f, 0.27f, 0.17f}};
        constexpr DustKind MeadowDust{.amount = 0.1f, .opacity = 0.53f, .color = {0.30f, 0.25f, 0.15f}};

        // At the edge of a road the kinds go over into each other, like the ground itself.
        DustKind MixDust(const World::GroundShares& ground)
        {
            const float sand = ground.sand * SandDust.amount;
            const float dirt = ground.dirt * DirtDust.amount;
            const float meadow = (1.0f - ground.sand - ground.dirt) * MeadowDust.amount;
            const float sum = sand + dirt + meadow;

            return DustKind{
                .amount = sum,
                .opacity = (SandDust.opacity * sand + DirtDust.opacity * dirt + MeadowDust.opacity * meadow) / sum,
                .color = (SandDust.color * sand + DirtDust.color * dirt + MeadowDust.color * meadow) / sum,
            };
        }

        // Digging starts at once and stops a little later.
        void UpdateStrain(TrackDust& dust, float speed, float turnSpeed, const TankHandling& handling, float seconds)
        {
            constexpr float RiseTime = 0.03f; // In seconds
            constexpr float FallTime = 0.18f;
            constexpr float TurnStrain = 0.75f;

            const float acceleration = std::max(std::abs(speed) - std::abs(dust.previousSpeed), 0.0f) / seconds;
            const float strain =
                std::min(acceleration / handling.acceleration + std::abs(turnSpeed) / handling.turnSpeed * TurnStrain, 1.0f);
            const float time = strain > dust.strain ? RiseTime : FallTime;
            dust.strain += (strain - dust.strain) * (1.0f - std::exp(-seconds / time));
            dust.previousSpeed = speed;
        }

        // The direction is the one in which the track throws the dust, on the ground.
        FlyingPuff CreatePuff(const glm::vec2& place, const glm::vec2& direction, const DustKind& kind,
                              Core::RandomGenerator& random)
        {
            constexpr float Spread = 0.22f; // In meters

            const float scale = random.Generate(0.75f, 1.25f);
            const glm::vec2 speed = direction * random.Generate(0.2f, 1.4f);

            return FlyingPuff{
                .position = glm::vec3(place.x + random.Generate(-Spread, Spread), random.Generate(0.05f, 0.25f),
                                      place.y + random.Generate(-Spread, Spread)),
                .velocity = glm::vec3(speed.x + random.Generate(-0.5f, 0.5f), random.Generate(0.3f, 1.0f),
                                      speed.y + random.Generate(-0.5f, 0.5f)),
                .startRadius = 0.30f * scale,
                .endRadius = 0.95f * scale,
                .lifeTime = random.Generate(0.8f, 1.4f),
                .color = kind.color * random.Generate(0.92f, 1.08f),
                .opacity = kind.opacity,
                .seed = random.Generate(0.0f, 1.0f),
            };
        }
    }

    void ThrowUpDust(entt::registry& registry, const World::GroundMap& ground, float seconds, Core::RandomGenerator& random,
                     PuffCloud& puffs)
    {
        // For one track at full speed on sand.
        constexpr float PuffsPerSecond = 34.0f;

        constexpr float SpeedPower = 1.4f; // A slow tank makes almost no dust
        constexpr float StrainShare = 0.6f;
        constexpr float MinSpeed = 0.15f; // In meters per second

        const auto tanks =
            registry.view<TrackDust, const TankRig, const TankTracks, const TankDrive, const World::Placement>();
        for (const auto [entity, dust, rig, tracks, drive, placement] : tanks.each())
        {
            std::array<float, SideCount> speeds{};
            for (std::size_t side = 0; side < SideCount; ++side)
                speeds[side] = (tracks.distances[side] - tracks.previousDistances[side]) / seconds;

            const float speed = (speeds[LeftSide] + speeds[RightSide]) * 0.5f;
            const float turnSpeed = (speeds[RightSide] - speeds[LeftSide]) * 0.5f / tracks.distanceFromMiddle;
            UpdateStrain(dust, speed, turnSpeed, drive.handling, seconds);

            // On the ground: X and Z. At the heading 0 the tank points to -Z.
            const glm::vec2 position(placement.position.x, placement.position.z);
            const glm::vec2 backwards(std::sin(placement.heading), std::cos(placement.heading));
            const glm::vec2 right(backwards.y, -backwards.x);

            for (std::size_t side = 0; side < SideCount; ++side)
            {
                if (std::abs(speeds[side]) < MinSpeed)
                    continue;

                // Dust rises where the track leaves the ground: at its front end when it runs backwards.
                const float way = speeds[side] > 0.0f ? 1.0f : -1.0f;
                const TankRig::Contact& contact = rig.tracks[side].contact;
                const glm::vec2 place =
                    position + right * contact.middle.x + backwards * (contact.middle.y + contact.size.y * 0.5f * way);

                const DustKind kind = MixDust(ground.Read(place));
                const float speedShare = std::min(std::abs(speeds[side]) / drive.handling.maxSpeed, 1.0f);
                const float strength = std::pow(speedShare, SpeedPower) + dust.strain * StrainShare;
                dust.duePuffs[side] += PuffsPerSecond * kind.amount * strength * seconds;
                for (; dust.duePuffs[side] >= 1.0f; dust.duePuffs[side] -= 1.0f)
                    puffs.Add(CreatePuff(place, backwards * way, kind, random));
            }
        }
    }
}
