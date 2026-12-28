#include "Gameplay/WaterEffects.h"

#include "Gameplay/TankDriving.h"
#include "World/Components.h"

#include <glm/common.hpp>
#include <glm/geometric.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

#include <algorithm>
#include <cmath>
#include <cstddef>

namespace SmallCaliber::Gameplay
{
    namespace
    {
        using MarkKind = Renderer::SurfaceMark::Kind;

        constexpr float WetTrackWay = 8.0f; // In meters

        // Everything that the effects are added to.
        struct Effects
        {
            const World::GroundMap& ground;
            Core::RandomGenerator& random;
            PuffCloud& puffs;
            FlyingDebris& debris;
            SurfaceMarks& marks;
        };

        // The axes of a tank on the ground: X and Z.
        struct TankAxes
        {
            glm::vec2 position{0.0f};
            glm::vec2 right{0.0f};
            glm::vec2 backwards{0.0f};
        };

        glm::vec2 GenerateOffset(Core::RandomGenerator& random, float reach)
        {
            return glm::vec2(random.Generate(-reach, reach), random.Generate(-reach, reach));
        }

        // The direction is the one in which most of the drops fly.
        void AddDrop(Effects& effects, glm::vec2 place, glm::vec2 velocity, float upwardSpeed)
        {
            constexpr glm::vec3 White(0.80f, 0.92f, 0.94f);
            constexpr glm::vec3 Blue(0.22f, 0.60f, 0.68f);
            constexpr float Spread = 0.16f; // In meters

            Core::RandomGenerator& random = effects.random;
            const glm::vec2 start = place + GenerateOffset(random, Spread);
            effects.debris.Add(FlyingPiece{
                .kind = Renderer::DebrisPiece::Kind::Drop,
                .position = glm::vec3(start.x, Renderer::WaterHeight + 0.05f, start.y),
                .velocity = glm::vec3(velocity.x, upwardSpeed, velocity.y),
                .radius = random.Generate(0.035f, 0.085f),
                .lifeTime = 2.0f, // It falls into the water earlier
                .color = glm::mix(Blue, White, random.Generate(0.0f, 1.0f)),
                .seed = random.Generate(0.0f, 1.0f),
                .restHeight = Renderer::WaterHeight,
            });
        }

        void AddMist(Effects& effects, glm::vec2 place, glm::vec2 velocity, float strength)
        {
            constexpr float Spread = 0.2f; // In meters

            Core::RandomGenerator& random = effects.random;
            const glm::vec2 start = place + GenerateOffset(random, Spread);
            const float scale = random.Generate(0.8f, 1.2f);
            effects.puffs.Add(FlyingPuff{
                .position = glm::vec3(start.x, random.Generate(0.05f, 0.25f), start.y),
                .velocity = glm::vec3(velocity.x, random.Generate(0.8f, 1.8f), velocity.y),
                .startRadius = 0.18f * scale,
                .endRadius = 0.62f * scale,
                .lifeTime = random.Generate(0.35f, 0.65f),
                .color = glm::vec3(0.72f, 0.84f, 0.88f),
                .opacity = 0.55f * strength,
                .seed = random.Generate(0.0f, 1.0f),
            });
        }

        void AddFoam(Effects& effects, glm::vec2 place, glm::vec2 velocity, float radius, float lifeTime)
        {
            constexpr float Spread = 0.10f; // In meters

            Core::RandomGenerator& random = effects.random;
            const float scale = random.Generate(0.75f, 1.25f);
            effects.marks.Add(MovingMark{
                .kind = MarkKind::Foam,
                .place = place + GenerateOffset(random, Spread),
                .velocity = velocity,
                .current = effects.ground.ReadCurrent(place),
                .startHalfSize = glm::vec2(radius * 0.55f * scale),
                .endHalfSize = glm::vec2(radius * 1.35f * scale),
                .lifeTime = lifeTime * random.Generate(0.8f, 1.2f),
                .heading = random.Generate(0.0f, 6.28f),
                .opacity = 0.92f,
                .seed = random.Generate(0.0f, 1.0f),
            });
        }

        void AddWave(Effects& effects, glm::vec2 place, float endRadius, float opacity)
        {
            effects.marks.Add(MovingMark{
                .kind = MarkKind::Wave,
                .place = place,
                .current = effects.ground.ReadCurrent(place),
                .startHalfSize = glm::vec2(0.5f),
                .endHalfSize = glm::vec2(endRadius),
                .lifeTime = 0.5f + endRadius * 0.32f,
                .heading = 0.0f,
                .opacity = opacity,
                .seed = effects.random.Generate(0.0f, 1.0f),
            });
        }

        // The front of the hull falls into the water next to a track. Most of the water flies to the side, like a wing.
        void AddSplash(Effects& effects, glm::vec2 place, glm::vec2 direction, glm::vec2 outside, float strength)
        {
            constexpr float DropCount = 70.0f;
            constexpr float MistCount = 16.0f;
            constexpr float FoamCount = 16.0f;

            Core::RandomGenerator& random = effects.random;
            const auto findPlace = [&]
            { return place + outside * random.Generate(-0.9f, 0.5f) - direction * random.Generate(0.0f, 0.9f); };
            const auto generateVelocity = [&](float speed)
            { return direction * (random.Generate(0.0f, 0.8f) * speed) + outside * (random.Generate(0.1f, 1.0f) * speed); };

            for (int count = static_cast<int>(DropCount * strength); count > 0; --count)
                AddDrop(effects, findPlace(), generateVelocity(1.6f + 3.4f * strength),
                        random.Generate(1.4f, 2.4f + 2.6f * strength));
            for (int count = static_cast<int>(MistCount * strength); count > 0; --count)
                AddMist(effects, findPlace(), generateVelocity(1.4f + 3.4f * strength), 0.6f + 0.4f * strength);
            for (int count = static_cast<int>(FoamCount * strength); count > 0; --count)
                AddFoam(effects, findPlace(), generateVelocity(1.4f + 3.0f * strength), 0.24f + 0.12f * strength, 1.5f);
            AddWave(effects, place, 1.3f + 1.4f * strength, 0.5f + 0.5f * strength);
        }

        // What a track does in this tick. The speed is above 0 forward.
        void AddTrackWater(Effects& effects, WaterEffects::Track& track, const TankRig::Contact& contact, const TankAxes& axes,
                           float hullLength, float speed, float maxSpeed, float seconds)
        {
            constexpr float MinSpeed = 0.15f; // In meters per second

            // For a track at full speed.
            constexpr float DropsPerSecond = 95.0f;
            constexpr float MistPerSecond = 15.0f;
            constexpr float BowFoamPerSecond = 42.0f;
            constexpr float WakeFoamPerSecond = 46.0f;

            const float way = speed >= 0.0f ? 1.0f : -1.0f;
            const glm::vec2 direction = axes.backwards * -way;
            const glm::vec2 outside = axes.right * (contact.middle.x > 0.0f ? 1.0f : -1.0f);
            const glm::vec2 middle = axes.position + axes.right * contact.middle.x + axes.backwards * contact.middle.y;
            const glm::vec2 front = middle + direction * (contact.size.y * 0.5f);
            const glm::vec2 rear = middle - direction * (contact.size.y * 0.5f);
            // The hull reaches farther than the track, and what happens under it is not seen.
            const glm::vec2 nose = front + direction * ((hullLength - contact.size.y) * 0.5f);
            const bool isFrontInWater = effects.ground.ReadWaterDepth(front) > 0.0f;
            const bool isRearInWater = effects.ground.ReadWaterDepth(rear) > 0.0f;
            const bool wasFrontInWater = track.isFrontInWater;
            track.isFrontInWater = isFrontInWater;
            if (isFrontInWater || isRearInWater || effects.ground.ReadWaterDepth(middle) > 0.0f)
                track.wetWay = WetTrackWay;

            if (std::abs(speed) < MinSpeed)
                return;

            Core::RandomGenerator& random = effects.random;
            const float speedShare = std::min(std::abs(speed) / maxSpeed, 1.0f);
            if (isFrontInWater)
            {
                if (!wasFrontInWater)
                    AddSplash(effects, nose, direction, outside, speedShare);

                // The wave in front of the tank runs to the side.
                for (int count = track.bowFoam.Release(BowFoamPerSecond * speedShare, seconds); count > 0; --count)
                    AddFoam(effects, nose + outside * random.Generate(-0.9f, 0.4f),
                            direction * (std::abs(speed) * 0.45f) +
                                outside * (std::abs(speed) * random.Generate(0.15f, 0.45f)),
                            0.24f, 0.9f);
            }

            if (isRearInWater)
            {
                // Along the side of the hull, too: there it is seen at once.
                glm::vec2 side = middle + outside * 0.45f - direction * random.Generate(-0.5f, 0.5f) * contact.size.y;
                if (effects.ground.ReadWaterDepth(side) <= 0.0f)
                    side = rear;
                for (int count = track.drops.Release(DropsPerSecond * speedShare * speedShare, seconds); count > 0; --count)
                    AddDrop(effects, rear,
                            direction * -random.Generate(0.3f, 0.5f * std::abs(speed)) +
                                outside * random.Generate(-0.7f, 1.1f),
                            random.Generate(1.2f, 3.4f));
                for (int count = track.mist.Release(MistPerSecond * speedShare * speedShare, seconds); count > 0; --count)
                    AddMist(effects, count % 2 == 0 ? rear : side, direction * -random.Generate(0.2f, 1.6f), speedShare);
                for (int count = track.wakeFoam.Release(WakeFoamPerSecond * speedShare, seconds); count > 0; --count)
                    AddFoam(effects, (count % 2 == 0 ? rear : side) + outside * random.Generate(-0.15f, 0.2f),
                            direction * (std::abs(speed) * -0.10f) + outside * random.Generate(-0.1f, 0.5f), 0.25f, 1.9f);
            }
        }

        // A wet track makes the ground wet at its front end, where it is laid down.
        void AddWetPrint(Effects& effects, WaterEffects::Track& track, const TankRig::Contact& contact, const TankAxes& axes,
                         float heading, float way)
        {
            constexpr float PrintDistance = 0.30f; // In meters
            constexpr float Overlap = 0.10f;       // To each side

            track.wayOfPrint += std::abs(way);
            if (track.wetWay <= 0.0f || track.wayOfPrint < PrintDistance)
                return;

            const float wetness = GetWetness(track);
            track.wayOfPrint = 0.0f;
            const glm::vec2 place = axes.position + axes.right * contact.middle.x +
                                    axes.backwards * (contact.middle.y + contact.size.y * (way > 0.0f ? -0.5f : 0.5f));
            if (effects.ground.ReadWaterDepth(place) > 0.0f)
                return;

            track.wetWay = std::max(track.wetWay - PrintDistance, 0.0f);
            const glm::vec2 halfSize(contact.size.x * 0.5f + 0.05f, PrintDistance * 0.5f + Overlap);
            effects.marks.Add(MovingMark{
                .kind = MarkKind::WetGround,
                .place = place,
                .startHalfSize = halfSize,
                .endHalfSize = halfSize,
                .lifeTime = glm::mix(6.0f, 16.0f, wetness),
                .heading = heading,
                .opacity = std::sqrt(wetness),
                .seed = effects.random.Generate(0.0f, 1.0f),
            });
        }

        // A place at the edge of the hull, in the axes of the tank.
        glm::vec2 GenerateHullPlace(Core::RandomGenerator& random, glm::vec2 hullSize)
        {
            const glm::vec2 half = hullSize * 0.5f;
            const float way = random.Generate(0.0f, 2.0f * (hullSize.x + hullSize.y));
            const float side = random.Generate(-1.0f, 1.0f) < 0.0f ? -1.0f : 1.0f;

            return way < 2.0f * hullSize.x ? glm::vec2(random.Generate(-half.x, half.x), side * half.y)
                                           : glm::vec2(side * half.x, random.Generate(-half.y, half.y));
        }

        void AddDrip(Effects& effects, glm::vec2 place, glm::vec2 velocity)
        {
            constexpr float SpotShare = 0.5f; // Not every drop leaves a spot

            Core::RandomGenerator& random = effects.random;
            const float height = random.Generate(0.35f, 0.75f);
            effects.debris.Add(FlyingPiece{
                .kind = Renderer::DebrisPiece::Kind::Drop,
                .position = glm::vec3(place.x, height, place.y),
                .velocity = glm::vec3(velocity.x * 0.5f, random.Generate(-0.6f, 0.2f), velocity.y * 0.5f),
                .radius = random.Generate(0.03f, 0.06f),
                .lifeTime = 1.0f,
                .color = glm::vec3(0.50f, 0.78f, 0.84f),
                .seed = random.Generate(0.0f, 1.0f),
                .restHeight = 0.0f,
            });

            if (effects.ground.ReadWaterDepth(place) > 0.0f || random.Generate(0.0f, 1.0f) > SpotShare)
                return;

            const float radius = random.Generate(0.08f, 0.17f);
            effects.marks.Add(MovingMark{
                .kind = MarkKind::WetGround,
                .place = place + velocity * 0.12f,
                .startHalfSize = glm::vec2(radius),
                .endHalfSize = glm::vec2(radius),
                .lifeTime = random.Generate(4.0f, 8.0f),
                .opacity = 0.8f,
                .seed = random.Generate(0.0f, 1.0f),
            });
        }
    }

    float GetWetness(const WaterEffects::Track& track) noexcept
    {
        return track.wetWay / WetTrackWay;
    }

    void AddWaterEffects(entt::registry& registry, const World::GroundMap& ground, float seconds,
                         Core::RandomGenerator& random, PuffCloud& puffs, FlyingDebris& debris, SurfaceMarks& marks)
    {
        constexpr float DryingTime = 3.0f; // Of the hull, in seconds
        constexpr float DripsPerSecond = 46.0f;
        constexpr float WavesPerSecond = 3.2f;     // At full speed
        constexpr float IdleWavesPerSecond = 0.7f; // The engine shakes a standing tank
        constexpr float HullFoamPerSecond = 26.0f;

        Effects effects{.ground = ground, .random = random, .puffs = puffs, .debris = debris, .marks = marks};
        const auto tanks =
            registry.view<WaterEffects, const TankRig, const TankTracks, const TankDrive, const World::Placement>();
        for (const auto [entity, water, rig, tracks, drive, placement] : tanks.each())
        {
            // At the heading 0 the tank points to -Z.
            const glm::vec2 backwards(std::sin(placement.heading), std::cos(placement.heading));
            const TankAxes axes{.position = glm::vec2(placement.position.x, placement.position.z),
                                .right = glm::vec2(backwards.y, -backwards.x),
                                .backwards = backwards};

            const TrackMovement movement = CalculateMovement(tracks, seconds);
            bool isInWater = false;
            for (std::size_t side = 0; side < SideCount; ++side)
            {
                const TankRig::Contact& contact = rig.tracks[side].contact;
                WaterEffects::Track& track = water.tracks[side];
                AddTrackWater(effects, track, contact, axes, rig.hullSize.y, movement.speeds[side], drive.handling.maxSpeed,
                              seconds);
                AddWetPrint(effects, track, contact, axes, placement.heading, movement.speeds[side] * seconds);
                isInWater = isInWater || ground.ReadWaterDepth(axes.position + axes.right * contact.middle.x +
                                                               axes.backwards * contact.middle.y) > 0.0f;
            }

            const glm::vec2 velocity = axes.backwards * -movement.speed;
            const float speedShare = std::min(std::abs(movement.speed) / drive.handling.maxSpeed, 1.0f);
            if (isInWater)
            {
                water.wetness = 1.0f;
                const float waveRate = glm::mix(IdleWavesPerSecond, WavesPerSecond, speedShare);
                for (int count = water.waves.Release(waveRate, seconds); count > 0; --count)
                    AddWave(effects, axes.position + velocity * 0.15f, 2.6f + 0.8f * speedShare, 0.45f + 0.4f * speedShare);

                // The current runs up against the side that looks to it.
                const glm::vec2 current = ground.ReadCurrent(axes.position);
                for (int count = water.hullFoam.Release(HullFoamPerSecond, seconds); count > 0; --count)
                {
                    const glm::vec2 offset = GenerateHullPlace(random, rig.hullSize);
                    const glm::vec2 outside = glm::normalize(axes.right * offset.x + axes.backwards * offset.y);
                    const glm::vec2 place = axes.position + axes.right * offset.x + axes.backwards * offset.y;
                    if (glm::dot(outside, current) < 0.0f && ground.ReadWaterDepth(place) > 0.0f)
                        AddFoam(effects, place, outside * 0.25f - current * 0.8f, 0.19f, 0.8f);
                }
            }
            else
            {
                water.wetness = std::max(water.wetness - seconds / DryingTime, 0.0f);
            }

            const float dripRate = DripsPerSecond * water.wetness * water.wetness * (isInWater ? 0.3f : 1.0f);
            for (int count = water.drips.Release(dripRate, seconds); count > 0; --count)
            {
                const glm::vec2 offset = GenerateHullPlace(random, rig.hullSize);
                AddDrip(effects, axes.position + axes.right * offset.x + axes.backwards * offset.y, velocity);
            }
        }
    }
}
