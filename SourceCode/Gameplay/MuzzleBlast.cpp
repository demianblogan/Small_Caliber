#include "Gameplay/MuzzleBlast.h"

#include "Core/Math/Angle.h"
#include "Gameplay/HullSway.h"
#include "Gameplay/TankDriving.h"
#include "Gameplay/TankTurret.h"
#include "Gameplay/TrackEffects.h"
#include "World/Components.h"

#include <glm/geometric.hpp>
#include <glm/trigonometric.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

#include <cmath>

namespace SmallCaliber::Gameplay
{
    namespace
    {
        // The flame of a tank that drives has to stay at its barrel.
        void AddFlames(const Shot& shot, const glm::vec3& side, const glm::vec3& tankVelocity, Core::RandomGenerator& random,
                       FlyingGlows& glows)
        {
            using Kind = Renderer::Glow::Kind;

            // The flame begins inside of the barrel, which slides back in the same moment.
            constexpr float RootDepth = 0.3f; // In meters

            constexpr float MainSize = 1.45f; // Half of the length, in meters
            glows.Add(FlyingGlow{.kind = Kind::Tongue,
                                 .position = shot.muzzle + shot.direction * (MainSize - RootDepth),
                                 .velocity = tankVelocity,
                                 .direction = shot.direction,
                                 .startSize = MainSize,
                                 .endSize = MainSize,
                                 .widthShare = 0.30f,
                                 .color = glm::vec3(3.0f, 0.85f, 0.09f),
                                 .lifeTime = 0.10f});

            constexpr float SideSize = 0.78f;
            for (const float sign : {-1.0f, 1.0f})
            {
                const glm::vec3 direction = glm::normalize(shot.direction * 0.35f + side * sign);
                glows.Add(FlyingGlow{.kind = Kind::Tongue,
                                     .position = shot.muzzle + direction * SideSize - shot.direction * RootDepth,
                                     .velocity = tankVelocity,
                                     .direction = direction,
                                     .startSize = SideSize,
                                     .endSize = SideSize,
                                     .widthShare = 0.34f,
                                     .color = glm::vec3(2.7f, 0.70f, 0.07f),
                                     .lifeTime = 0.085f});
            }

            glows.Add(FlyingGlow{.kind = Kind::Ball,
                                 .position = shot.muzzle + shot.direction * 0.5f,
                                 .velocity = tankVelocity,
                                 .startSize = 2.0f,
                                 .endSize = 2.3f,
                                 .color = glm::vec3(1.1f, 0.42f, 0.08f),
                                 .opacity = 0.55f,
                                 .lifeTime = 0.12f});

            constexpr int FireCount = 6;
            for (int index = 0; index < FireCount; ++index)
                glows.Add(FlyingGlow{.kind = Kind::Fire,
                                     .position = shot.muzzle + shot.direction * random.Generate(0.1f, 0.8f) +
                                                 side * random.Generate(-0.12f, 0.12f),
                                     .velocity = tankVelocity + shot.direction * random.Generate(2.0f, 7.0f),
                                     .startSize = 0.20f,
                                     .endSize = 0.42f,
                                     .lifeTime = random.Generate(0.10f, 0.20f),
                                     .airResistance = 6.0f,
                                     .seed = random.Generate(0.0f, 1.0f)});
        }

        void AddSparks(const Shot& shot, const glm::vec3& tankVelocity, Core::RandomGenerator& random, FlyingGlows& glows)
        {
            constexpr int Count = 9;
            constexpr float Speed = 3.2f; // In meters per second

            for (int index = 0; index < Count; ++index)
            {
                const float angle = random.Generate(0.0f, glm::radians(360.0f));
                const float spread = Speed * random.Generate(0.25f, 1.0f);
                const glm::vec3 drift(std::cos(angle) * spread, Speed * random.Generate(0.3f, 0.9f), std::sin(angle) * spread);
                glows.Add(FlyingGlow{.kind = Renderer::Glow::Kind::Tail,
                                     .position = shot.muzzle + shot.direction * 0.3f,
                                     .velocity = tankVelocity + shot.direction * Speed + drift,
                                     .startSize = 0.38f,
                                     .endSize = 0.12f,
                                     .widthShare = 0.10f,
                                     .color = glm::vec3(7.0f, 3.0f, 0.6f),
                                     .lifeTime = random.Generate(0.18f, 0.55f),
                                     .airResistance = 1.0f,
                                     .fall = 9.0f});
            }
        }

        void AddSmoke(const Shot& shot, const glm::vec3& side, Core::RandomGenerator& random, PuffCloud& puffs)
        {
            constexpr int Count = 6;
            constexpr float Length = 1.1f; // Of the haze before the barrel, in meters

            for (int index = 0; index < Count; ++index)
            {
                const float distance = 0.2f + Length * static_cast<float>(index) / static_cast<float>(Count - 1);
                const float brightness = 0.52f * random.Generate(0.88f, 1.12f);
                const float size = random.Generate(0.8f, 1.2f);
                puffs.Add(FlyingPuff{
                    .position = shot.muzzle + shot.direction * distance + side * random.Generate(-0.1f, 0.1f),
                    .velocity =
                        shot.direction * random.Generate(1.0f, 4.0f) + glm::vec3(0.0f, random.Generate(0.1f, 0.4f), 0.0f),
                    .startRadius = 0.22f * size,
                    .endRadius = 0.75f * size,
                    .lifeTime = 0.75f * random.Generate(0.75f, 1.25f),
                    .color = brightness * glm::vec3(1.03f, 1.0f, 0.97f),
                    .opacity = 0.30f,
                    .seed = random.Generate(0.0f, 1.0f),
                });
            }
        }

        // The wave presses on the ground below the end of the barrel and drives its dust apart.
        void AddDust(glm::vec2 place, const World::GroundMap& ground, Core::RandomGenerator& random, PuffCloud& puffs)
        {
            constexpr float MaxCount = 11.0f;

            if (ground.ReadWaterDepth(place) > 0.0f || ground.IsOnBridge(place))
                return;

            const DustKind dust = GetDust(ground.Read(place));
            for (int count = static_cast<int>(std::lround(MaxCount * dust.amount)); count > 0; --count)
            {
                const float angle = random.Generate(0.0f, glm::radians(360.0f));
                const glm::vec3 direction(std::cos(angle), 0.0f, std::sin(angle));
                const float size = random.Generate(0.8f, 1.2f);
                puffs.Add(FlyingPuff{
                    .position = glm::vec3(place.x, 0.15f, place.y) + direction * 0.4f,
                    .velocity = direction * random.Generate(1.5f, 3.4f) + glm::vec3(0.0f, 0.4f, 0.0f),
                    .startRadius = 0.22f * size,
                    .endRadius = 0.80f * size,
                    .lifeTime = 0.9f * random.Generate(0.75f, 1.25f),
                    .color = dust.color * random.Generate(0.88f, 1.12f),
                    .opacity = 0.45f,
                    .seed = random.Generate(0.0f, 1.0f),
                });
            }
        }

        // The jet of gas runs over the water before the barrel. It is faster than the waves, so it drives one wave forward
        // before it, like a ship, and behind the tank the water stays calm. Spray flies along with it.
        void BlowOverWater(const Shot& shot, const World::GroundMap& ground, Core::RandomGenerator& random,
                           WaterMotion& waterMotion, PuffCloud& puffs)
        {
            constexpr int StepCount = 13;
            constexpr int TicksPerStep = 2;
            constexpr float FirstDistance = 0.3f; // From the end of the barrel, in meters
            constexpr float StepLength = 0.30f;
            constexpr float Speed = 2.3f;       // That the water gets, in meters per second
            constexpr float WidthShare = 0.30f; // Of the distance, to each side

            const glm::vec2 way = glm::normalize(glm::vec2(shot.direction.x, shot.direction.z));
            const glm::vec2 side(-way.y, way.x);
            const glm::vec2 muzzle(shot.muzzle.x, shot.muzzle.z);
            const auto isWater = [&](glm::vec2 place)
            { return ground.ReadWaterDepth(place) > 0.0f && !ground.IsOnBridge(place); };
            const auto push = [&](glm::vec2 place, float radius, float speed, float foam, int step)
            {
                if (isWater(place))
                    waterMotion.Add({.place = place, .radius = radius, .speed = speed, .foam = foam}, step * TicksPerStep);
            };

            for (int step = 0; step < StepCount; ++step)
            {
                const float share = static_cast<float>(step) / StepCount;
                const float distance = FirstDistance + StepLength * static_cast<float>(step);
                const float strength = Speed * (1.0f - share * share) * random.Generate(0.85f, 1.15f);
                const float halfWidth = 0.10f + distance * WidthShare;
                const float radius = (0.17f + distance * 0.055f) * random.Generate(0.8f, 1.2f);
                // Torn by the gas: a smooth hollow would look like glass.
                for (const float place : {-0.85f, -0.3f, 0.3f, 0.85f})
                {
                    const glm::vec2 middle =
                        muzzle + way * distance + side * (halfWidth * (place + random.Generate(-0.3f, 0.3f)));
                    const float force = strength * random.Generate(0.3f, 1.3f);
                    push(middle, radius, -force, 0.16f * (1.0f - share), step);
                    push(middle + way * (radius * 1.5f), radius, force, 0.0f, step);
                }

                if (const glm::vec2 place = muzzle + way * distance; isWater(place))
                    puffs.Add(FlyingPuff{
                        .position = glm::vec3(place.x, 0.12f, place.y) +
                                    glm::vec3(side.x, 0.0f, side.y) * (halfWidth * random.Generate(-1.0f, 1.0f)),
                        .velocity =
                            shot.direction * random.Generate(2.5f, 5.5f) + glm::vec3(0.0f, random.Generate(0.2f, 0.9f), 0.0f),
                        .startRadius = 0.14f + 0.05f * distance,
                        .endRadius = 0.40f + 0.12f * distance,
                        .lifeTime = random.Generate(0.35f, 0.65f),
                        .color = glm::vec3(0.72f, 0.84f, 0.88f),
                        .opacity = 0.42f * (1.0f - 0.6f * share),
                        .seed = random.Generate(0.0f, 1.0f),
                        .delay = static_cast<float>(step * TicksPerStep) / 60.0f,
                    });
            }
        }
    }

    void AddMuzzleBlast(entt::registry& registry, const Shot& shot, const World::GroundMap& ground,
                        Core::RandomGenerator& random, FlyingGlows& glows, PuffCloud& puffs, ShockWaves& waves,
                        WaterMotion& waterMotion)
    {
        constexpr float KickSpeed = 0.75f; // Of the hull, in radians per second
        constexpr glm::vec3 LampColor = 15.0f * glm::vec3(1.0f, 0.56f, 0.22f);

        const TankDrive& drive = registry.get<TankDrive>(shot.tank);
        const float heading = registry.get<World::Placement>(shot.tank).heading;
        const glm::vec3 tankVelocity = glm::vec3(-std::sin(heading), 0.0f, -std::cos(heading)) * drive.speed;
        const glm::vec3 side(-shot.direction.z, 0.0f, shot.direction.x);

        AddFlames(shot, side, tankVelocity, random, glows);
        AddSparks(shot, tankVelocity, random, glows);
        glows.AddLamp(
            FadingLamp{.lamp = {.position = shot.muzzle + shot.direction * 0.9f, .color = LampColor}, .lifeTime = 0.12f});
        AddSmoke(shot, side, random, puffs);

        constexpr float WavePower = 1.15f;
        const glm::vec3 waveMiddle = shot.muzzle + shot.direction * 0.8f;
        const glm::vec2 place(waveMiddle.x, waveMiddle.z);

        // The gas leaves the barrel forward, so the grass beside and behind it stands still.
        const glm::vec2 waveDirection = glm::normalize(glm::vec2(shot.direction.x, shot.direction.z));
        waves.AddCone(glm::vec2(shot.muzzle.x, shot.muzzle.z) - waveDirection * 0.4f, waveDirection, WavePower);
        AddDust(place, ground, random, puffs);
        BlowOverWater(shot, ground, random, waterMotion, puffs);

        // The side of the hull above which the gun has fired rises.
        const float turretTurn = Core::CalculateTurn(heading, registry.get<TankTurret>(shot.tank).heading);
        HullTilt& tiltSpeed = registry.get<HullSway>(shot.tank).tiltSpeed;
        tiltSpeed.pitch += KickSpeed * std::cos(turretTurn) * drive.handling.pitchSway;
        tiltSpeed.roll -= KickSpeed * std::sin(turretTurn) * drive.handling.rollSway;
    }
}
