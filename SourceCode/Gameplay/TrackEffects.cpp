#include "Gameplay/TrackEffects.h"

#include "Gameplay/TankDriving.h"
#include "World/Components.h"

#include <glm/common.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

#include <algorithm>
#include <array>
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

        // The color of the clods, in linear numbers.
        constexpr glm::vec3 SandClodColor(0.460f, 0.330f, 0.170f);
        constexpr glm::vec3 DirtClodColor(0.130f, 0.075f, 0.042f);
        constexpr glm::vec3 MeadowClodColor(0.095f, 0.058f, 0.032f); // Wet earth from between the roots

        // The greens of the blades in Grass.hlsl, but lighter: torn blades show their pale lower side, and so they can be seen
        // above the others.
        constexpr std::array ShredColors{glm::vec3(0.230f, 0.340f, 0.090f), glm::vec3(0.170f, 0.290f, 0.070f),
                                         glm::vec3(0.120f, 0.230f, 0.060f)};

        // Digging starts at once and stops a little later.
        void UpdateStrain(TrackEffects& effects, float speed, float turnSpeed, const TankHandling& handling, float seconds)
        {
            constexpr float RiseTime = 0.03f; // In seconds
            constexpr float FallTime = 0.18f;
            constexpr float TurnStrain = 0.75f;

            const float acceleration = std::max(std::abs(speed) - std::abs(effects.previousSpeed), 0.0f) / seconds;
            const float strain =
                std::min(acceleration / handling.acceleration + std::abs(turnSpeed) / handling.turnSpeed * TurnStrain, 1.0f);
            const float time = strain > effects.strain ? RiseTime : FallTime;
            effects.strain += (strain - effects.strain) * (1.0f - std::exp(-seconds / time));
            effects.previousSpeed = speed;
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

        // Clods and shreds are thrown in the same way, only at other speeds.
        glm::vec3 CreateThrowVelocity(const glm::vec2& direction, float lowest, float highest, float spread,
                                      Core::RandomGenerator& random)
        {
            const glm::vec2 speed = direction * random.Generate(lowest, highest);

            return glm::vec3(speed.x + random.Generate(-spread, spread), random.Generate(2.2f, 4.4f),
                             speed.y + random.Generate(-spread, spread));
        }

        FlyingPiece CreateClod(const glm::vec2& place, const glm::vec2& direction, const World::GroundShares& ground,
                               Core::RandomGenerator& random)
        {
            constexpr float Spread = 0.18f; // In meters
            constexpr float LargeShare = 0.2f;
            constexpr float LargeScale = 1.4f;

            // On the meadow it is seen only above the blades.
            const float startHeight = glm::mix(0.45f, 0.12f, ground.dirt + ground.sand);
            const float material = random.Generate(0.0f, 1.0f);
            const glm::vec3& color = material < ground.sand                 ? SandClodColor
                                     : material < ground.sand + ground.dirt ? DirtClodColor
                                                                            : MeadowClodColor;
            const float scale = random.Generate(0.0f, 1.0f) < LargeShare ? LargeScale : 1.0f;

            return FlyingPiece{
                .kind = Renderer::DebrisPiece::Kind::Clod,
                .position = glm::vec3(place.x + random.Generate(-Spread, Spread), startHeight,
                                      place.y + random.Generate(-Spread, Spread)),
                .velocity = CreateThrowVelocity(direction, 0.8f, 3.6f, 0.9f, random),
                .radius = random.Generate(0.065f, 0.12f) * scale,
                .lifeTime = random.Generate(1.6f, 3.0f),
                .turn = random.Generate(0.0f, 6.28f),
                .turnSpeed = random.Generate(-9.0f, 9.0f),
                .color = color * random.Generate(0.8f, 1.25f),
                .seed = random.Generate(0.0f, 1.0f),
            };
        }

        FlyingPiece CreateShred(const glm::vec2& place, const glm::vec2& direction, Core::RandomGenerator& random)
        {
            constexpr float Spread = 0.25f; // In meters

            const auto color = static_cast<std::size_t>(random.Generate(0.0f, static_cast<float>(ShredColors.size())));

            return FlyingPiece{
                .kind = Renderer::DebrisPiece::Kind::GrassShred,
                .position = glm::vec3(place.x + random.Generate(-Spread, Spread), random.Generate(0.4f, 0.7f),
                                      place.y + random.Generate(-Spread, Spread)),
                .velocity = CreateThrowVelocity(direction, 0.5f, 2.6f, 1.1f, random),
                .radius = random.Generate(0.14f, 0.24f),
                .lifeTime = random.Generate(1.2f, 2.2f),
                .turn = random.Generate(0.0f, 6.28f),
                .turnSpeed = random.Generate(-7.0f, 7.0f),
                .color = ShredColors[std::min(color, ShredColors.size() - 1)],
                .seed = random.Generate(0.0f, 1.0f),
            };
        }

        // Adds what comes in this tick to what is due and takes the whole things out of it.
        int TakeDue(float& due, float added)
        {
            due += added;
            const float count = std::floor(due);
            due -= count;

            return static_cast<int>(count);
        }
    }

    void AddTrackEffects(entt::registry& registry, const World::GroundMap& ground, float seconds,
                         Core::RandomGenerator& random, PuffCloud& puffs, FlyingDebris& debris)
    {
        // For one track. Dust depends mostly on the speed, clods and shreds more on the digging.
        constexpr float PuffsPerSecond = 34.0f;
        constexpr float PuffStrainShare = 0.6f;
        constexpr float PuffSpeedPower = 1.4f; // A slow tank makes almost no dust
        constexpr float ClodsPerSecond = 26.0f;
        constexpr float ClodSpeedShare = 0.45f;
        constexpr float MeadowClodShare = 0.55f;
        constexpr float ShredsPerSecond = 26.0f;
        constexpr float ShredSpeedShare = 0.35f;
        constexpr float ShredStrainShare = 1.3f;

        constexpr float MinSpeed = 0.15f; // In meters per second

        const auto tanks =
            registry.view<TrackEffects, const TankRig, const TankTracks, const TankDrive, const World::Placement>();
        for (const auto [entity, effects, rig, tracks, drive, placement] : tanks.each())
        {
            std::array<float, SideCount> speeds{};
            for (std::size_t side = 0; side < SideCount; ++side)
                speeds[side] = (tracks.distances[side] - tracks.previousDistances[side]) / seconds;

            const float speed = (speeds[LeftSide] + speeds[RightSide]) * 0.5f;
            const float turnSpeed = (speeds[RightSide] - speeds[LeftSide]) * 0.5f / tracks.distanceFromMiddle;
            UpdateStrain(effects, speed, turnSpeed, drive.handling, seconds);

            // On the ground: X and Z. At the heading 0 the tank points to -Z.
            const glm::vec2 position(placement.position.x, placement.position.z);
            const glm::vec2 backwards(std::sin(placement.heading), std::cos(placement.heading));
            const glm::vec2 right(backwards.y, -backwards.x);

            for (std::size_t side = 0; side < SideCount; ++side)
            {
                if (std::abs(speeds[side]) < MinSpeed)
                    continue;

                // Everything flies up where the track leaves the ground: at its front end when it runs backwards.
                const float way = speeds[side] > 0.0f ? 1.0f : -1.0f;
                const TankRig::Contact& contact = rig.tracks[side].contact;
                const glm::vec2 place =
                    position + right * contact.middle.x + backwards * (contact.middle.y + contact.size.y * 0.5f * way);

                const glm::vec2 direction = backwards * way;
                const World::GroundShares shares = ground.Read(place);
                const float meadow = 1.0f - shares.dirt - shares.sand;
                const float speedShare = std::min(std::abs(speeds[side]) / drive.handling.maxSpeed, 1.0f);

                const DustKind dust = MixDust(shares);
                const float puffStrength = std::pow(speedShare, PuffSpeedPower) + effects.strain * PuffStrainShare;
                const float puffRate = PuffsPerSecond * dust.amount * puffStrength;
                for (int count = TakeDue(effects.duePuffs[side], puffRate * seconds); count > 0; --count)
                    puffs.Add(CreatePuff(place, direction, dust, random));

                const float clodRate =
                    ClodsPerSecond * glm::mix(1.0f, MeadowClodShare, meadow) * (speedShare * ClodSpeedShare + effects.strain);
                for (int count = TakeDue(effects.dueClods[side], clodRate * seconds); count > 0; --count)
                    debris.Add(CreateClod(place, direction, shares, random));

                const float shredRate =
                    ShredsPerSecond * meadow * (speedShare * ShredSpeedShare + effects.strain * ShredStrainShare);
                for (int count = TakeDue(effects.dueShreds[side], shredRate * seconds); count > 0; --count)
                    debris.Add(CreateShred(place, direction, random));
            }
        }
    }
}
