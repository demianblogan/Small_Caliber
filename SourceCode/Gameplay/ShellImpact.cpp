#include "Gameplay/ShellImpact.h"

#include "Gameplay/HullSway.h"
#include "Gameplay/TankDriving.h"
#include "Gameplay/TrackEffects.h"
#include "Renderer/WaterData.h"
#include "World/Components.h"

#include <glm/common.hpp>
#include <glm/geometric.hpp>
#include <glm/trigonometric.hpp>
#include <glm/vec3.hpp>

#include <cmath>
#include <initializer_list>

namespace SmallCaliber::Gameplay
{
    namespace
    {
        using PieceKind = Renderer::DebrisPiece::Kind;
        using GlowKind = Renderer::Glow::Kind;

        constexpr float FullTurn = glm::radians(360.0f);

        // Where an explosion is and where its pieces can fly.
        struct Explosion
        {
            glm::vec3 place{0.0f};

            // Away from the thing that was hit, along the ground. Zero on the ground, where everything flies to all sides.
            glm::vec3 outside{0.0f};
        };

        // Many pieces of one kind. Lengths are in meters, speeds in meters per second.
        struct PieceGroup
        {
            PieceKind kind = PieceKind::Clod;
            int count = 0;
            glm::vec2 radius{0.1f}; // The smallest and the largest one
            float speed = 1.0f;     // To the sides, at most
            float upwardSpeed = 1.0f;
            glm::vec2 lifeTime{1.0f, 2.0f}; // In seconds
            glm::vec3 color{1.0f};
            float heat = 0.0f;
        };

        glm::vec3 GenerateOffset(Core::RandomGenerator& random, float reach, float height)
        {
            return glm::vec3(random.Generate(-reach, reach), random.Generate(0.0f, height), random.Generate(-reach, reach));
        }

        // Up and to all sides, but away from the thing that was hit.
        glm::vec3 GenerateVelocity(Core::RandomGenerator& random, const Explosion& explosion, float speed, float upwardSpeed)
        {
            constexpr float OutsideShare = 0.75f;

            const float angle = random.Generate(0.0f, FullTurn);
            const float sideSpeed = speed * std::sqrt(random.Generate(0.0f, 1.0f));

            return glm::vec3(std::cos(angle) * sideSpeed, upwardSpeed * random.Generate(0.35f, 1.0f),
                             std::sin(angle) * sideSpeed) +
                   explosion.outside * (speed * OutsideShare);
        }

        void AddPieces(const Explosion& explosion, const PieceGroup& group, ImpactEffects& effects)
        {
            Core::RandomGenerator& random = effects.random;
            for (int index = 0; index < group.count; ++index)
                effects.debris.Add(FlyingPiece{
                    .kind = group.kind,
                    .position = explosion.place + GenerateOffset(random, 0.2f, 0.3f),
                    .velocity = GenerateVelocity(random, explosion, group.speed, group.upwardSpeed),
                    .radius = random.Generate(group.radius.x, group.radius.y),
                    .lifeTime = random.Generate(group.lifeTime.x, group.lifeTime.y),
                    .turn = random.Generate(0.0f, FullTurn),
                    .turnSpeed = random.Generate(-14.0f, 14.0f),
                    .color = group.color * random.Generate(0.7f, 1.3f),
                    .seed = random.Generate(0.0f, 1.0f),
                    .heat = group.heat,
                });
        }

        // What the material itself throws around. The colors are linear.
        void AddMaterialPieces(const Explosion& explosion, Material material, ImpactEffects& effects)
        {
            const auto add = [&](const PieceGroup& group) { AddPieces(explosion, group, effects); };
            const auto addClods = [&](const glm::vec3& color)
            {
                add({.count = 30, .radius = {0.07f, 0.17f}, .speed = 3.2f, .upwardSpeed = 7.5f, .color = color});
                add({.count = 6, .radius = {0.17f, 0.25f}, .speed = 2.2f, .upwardSpeed = 6.0f, .color = color});
            };

            switch (material)
            {
                case Material::Meadow:
                    addClods(glm::vec3(0.085f, 0.052f, 0.029f));
                    for (const glm::vec3& green : {glm::vec3(0.170f, 0.290f, 0.070f), glm::vec3(0.120f, 0.230f, 0.060f)})
                        add({.kind = PieceKind::GrassShred,
                             .count = 13,
                             .radius = {0.15f, 0.27f},
                             .speed = 4.6f,
                             .upwardSpeed = 6.5f,
                             .color = green});
                    break;
                case Material::Earth:
                    addClods(glm::vec3(0.130f, 0.075f, 0.042f));
                    break;
                case Material::Sand:
                    addClods(glm::vec3(0.460f, 0.330f, 0.170f));
                    break;
                case Material::Water:
                    break; // See AddSplash()
                case Material::Stone:
                    add({.kind = PieceKind::Chip,
                         .count = 9,
                         .radius = {0.14f, 0.26f},
                         .speed = 3.2f,
                         .upwardSpeed = 5.0f,
                         .lifeTime = {1.3f, 2.6f},
                         .color = glm::vec3(0.270f, 0.265f, 0.250f)});
                    add({.kind = PieceKind::Chip,
                         .count = 26,
                         .radius = {0.05f, 0.12f},
                         .speed = 4.8f,
                         .upwardSpeed = 6.5f,
                         .lifeTime = {1.3f, 2.6f},
                         .color = glm::vec3(0.330f, 0.320f, 0.300f)});
                    break;
                case Material::Wood:
                    add({.kind = PieceKind::Splinter,
                         .count = 30,
                         .radius = {0.10f, 0.30f},
                         .speed = 4.0f,
                         .upwardSpeed = 6.5f,
                         .lifeTime = {1.2f, 2.4f},
                         .color = glm::vec3(0.420f, 0.250f, 0.110f)});
                    break;
                case Material::Metal:
                    // The hot splinters of the shell, bare steel and flakes of the paint.
                    add({.kind = PieceKind::Chip,
                         .count = 16,
                         .radius = {0.07f, 0.16f},
                         .speed = 5.5f,
                         .upwardSpeed = 6.0f,
                         .lifeTime = {1.3f, 2.6f},
                         .color = glm::vec3(0.100f, 0.100f, 0.110f),
                         .heat = 1.0f});
                    add({.kind = PieceKind::Chip,
                         .count = 12,
                         .radius = {0.05f, 0.10f},
                         .speed = 6.5f,
                         .upwardSpeed = 7.0f,
                         .lifeTime = {1.3f, 2.6f},
                         .color = glm::vec3(0.220f, 0.220f, 0.240f),
                         .heat = 0.6f});
                    break;
                case Material::Cloth:
                    add({.kind = PieceKind::GrassShred,
                         .count = 24,
                         .radius = {0.12f, 0.28f},
                         .speed = 3.6f,
                         .upwardSpeed = 5.0f,
                         .lifeTime = {1.4f, 2.6f},
                         .color = glm::vec3(0.170f, 0.180f, 0.090f)});
                    break;
                case Material::Straw:
                    add({.kind = PieceKind::GrassShred,
                         .count = 60,
                         .radius = {0.10f, 0.22f},
                         .speed = 4.4f,
                         .upwardSpeed = 7.0f,
                         .lifeTime = {2.0f, 4.0f},
                         .color = glm::vec3(0.500f, 0.340f, 0.090f)});
                    break;
            }
        }

        // Fire hides the light of the sparks, so it is over before they are.
        void AddFire(const Explosion& explosion, Material material, ImpactEffects& effects)
        {
            Core::RandomGenerator& random = effects.random;
            const glm::vec3 middle = explosion.place + explosion.outside * 0.3f + glm::vec3(0.0f, 0.35f, 0.0f);

            effects.glows.Add(FlyingGlow{.kind = GlowKind::Ball,
                                         .position = middle,
                                         .startSize = 2.0f,
                                         .endSize = 2.4f,
                                         .color = glm::vec3(1.8f, 0.70f, 0.14f),
                                         .opacity = 0.7f,
                                         .lifeTime = 0.16f});

            // Short flames to all sides make a star out of the first moment.
            constexpr int FlameCount = 7;
            for (int index = 0; index < FlameCount; ++index)
            {
                const float angle = (static_cast<float>(index) + random.Generate(-0.3f, 0.3f)) * FullTurn / FlameCount;
                const glm::vec3 direction = glm::normalize(
                    glm::vec3(std::cos(angle), random.Generate(0.2f, 0.8f), std::sin(angle)) + explosion.outside * 0.6f);
                const float size = random.Generate(0.55f, 0.95f);
                effects.glows.Add(FlyingGlow{.kind = GlowKind::Tongue,
                                             .position = middle + direction * size,
                                             .direction = direction,
                                             .startSize = size,
                                             .endSize = size * 1.2f,
                                             .widthShare = 0.30f,
                                             .color = glm::vec3(3.4f, 1.3f, 0.20f),
                                             .lifeTime = 0.08f});
            }

            constexpr int FireCount = 12;
            for (int index = 0; index < FireCount; ++index)
                effects.glows.Add(FlyingGlow{.kind = GlowKind::Fire,
                                             .position = explosion.place + GenerateOffset(random, 0.25f, 0.4f),
                                             .velocity = GenerateVelocity(random, explosion, 5.0f, 4.2f),
                                             .startSize = 0.30f,
                                             .endSize = random.Generate(0.65f, 1.05f),
                                             .lifeTime = random.Generate(0.21f, 0.38f),
                                             .airResistance = 5.5f,
                                             .seed = random.Generate(0.0f, 1.0f)});

            const int sparkCount = material == Material::Metal ? 34 : material == Material::Stone ? 14 : 8;
            for (int index = 0; index < sparkCount; ++index)
                effects.glows.Add(FlyingGlow{.kind = GlowKind::Tail,
                                             .position = middle,
                                             .velocity = GenerateVelocity(random, explosion, 7.0f, 6.0f),
                                             .startSize = 0.30f,
                                             .endSize = 0.10f,
                                             .widthShare = 0.12f,
                                             .color = glm::vec3(7.0f, 3.0f, 0.6f),
                                             .lifeTime = random.Generate(0.18f, 0.55f),
                                             .airResistance = 1.0f,
                                             .fall = 9.0f});

            effects.glows.AddLamp(FadingLamp{
                .lamp = {.position = middle + glm::vec3(0.0f, 0.5f, 0.0f), .color = 18.0f * glm::vec3(1.0f, 0.56f, 0.22f)},
                .lifeTime = 0.20f});
        }

        DustKind GetMaterialDust(Material material, const World::GroundShares& ground)
        {
            switch (material)
            {
                case Material::Stone:
                    return DustKind{.amount = 1.0f, .opacity = 0.78f, .color = glm::vec3(0.40f, 0.39f, 0.37f)};
                case Material::Wood:
                    return DustKind{.amount = 0.8f, .opacity = 0.70f, .color = glm::vec3(0.42f, 0.30f, 0.18f)};
                case Material::Metal:
                    return DustKind{.amount = 0.5f, .opacity = 0.70f, .color = glm::vec3(0.34f, 0.34f, 0.35f)};
                case Material::Cloth:
                    return DustKind{.amount = 0.6f, .opacity = 0.65f, .color = glm::vec3(0.36f, 0.34f, 0.26f)};
                case Material::Straw:
                    return DustKind{.amount = 1.0f, .opacity = 0.60f, .color = glm::vec3(0.55f, 0.43f, 0.20f)};
                case Material::Sand:
                    return DustKind{.amount = 1.0f, .opacity = 0.78f, .color = glm::vec3(0.62f, 0.47f, 0.26f)};
                default:
                    // Tracks hardly get dust out of a meadow, an explosion digs deeper.
                    return DustKind{.amount = 0.8f, .opacity = 0.78f, .color = GetDust(ground).color};
            }
        }

        // The fountain of dust and the gray smoke that is left of the fire.
        void AddSmoke(const Explosion& explosion, const DustKind& dust, ImpactEffects& effects)
        {
            constexpr float DustCount = 14.0f;
            constexpr int SmokeCount = 7;

            Core::RandomGenerator& random = effects.random;
            for (int count = static_cast<int>(std::lround(DustCount * dust.amount)); count > 0; --count)
            {
                const float scale = random.Generate(0.8f, 1.2f);
                effects.puffs.Add(FlyingPuff{
                    .position = explosion.place + GenerateOffset(random, 0.25f, 0.3f),
                    .velocity = GenerateVelocity(random, explosion, 3.6f, 6.5f),
                    .startRadius = 0.24f * scale,
                    .endRadius = 0.85f * scale,
                    .lifeTime = 1.1f * random.Generate(0.75f, 1.25f),
                    .color = dust.color * random.Generate(0.88f, 1.12f),
                    .opacity = dust.opacity,
                    .seed = random.Generate(0.0f, 1.0f),
                    .rise = -1.5f,
                });
            }

            for (int index = 0; index < SmokeCount; ++index)
            {
                const float scale = random.Generate(0.8f, 1.2f);
                effects.puffs.Add(FlyingPuff{
                    .position = explosion.place + GenerateOffset(random, 0.3f, 0.4f),
                    .velocity = GenerateVelocity(random, explosion, 1.9f, 3.0f),
                    .startRadius = 0.35f * scale,
                    .endRadius = 1.05f * scale,
                    .lifeTime = 1.45f * random.Generate(0.75f, 1.25f),
                    .color = glm::vec3(0.21f, 0.20f, 0.19f) * random.Generate(0.88f, 1.12f),
                    .opacity = 0.60f,
                    .seed = random.Generate(0.0f, 1.0f),
                    .rise = 1.3f,
                    .delay = random.Generate(0.06f, 0.16f),
                });
            }
        }

        // Presses the earth down, lays the grass around it and burns both. It stays until the level starts anew.
        void AddBurntSpot(const Explosion& explosion, Material material, ImpactEffects& effects)
        {
            const bool isSand = material == Material::Sand; // It does not burn
            const float radius = (isSand ? 1.0f : 1.2f) * effects.random.Generate(0.9f, 1.1f);
            effects.prints.push_back(Renderer::TrackPrint{.middle = glm::vec2(explosion.place.x, explosion.place.z),
                                                          .halfWidth = radius,
                                                          .halfLength = radius,
                                                          .burn = isSand ? 0.7f : 1.0f,
                                                          .seed = effects.random.Generate(0.0f, 1.0f)});
        }

        struct SheetGroup
        {
            int count = 0;
            float reach = 0.0f;    // Around the middle, in meters
            glm::vec2 speed{0.0f}; // To the sides
            glm::vec2 upwardSpeed{0.0f};
            glm::vec2 radius{0.1f};
            float growth = 1.0f;
            float maxDelay = 0.0f;
        };

        void AddSheets(const glm::vec3& place, const SheetGroup& group, ImpactEffects& effects)
        {
            Core::RandomGenerator& random = effects.random;
            for (int index = 0; index < group.count; ++index)
            {
                const float angle = random.Generate(0.0f, FullTurn);
                const glm::vec3 direction(std::cos(angle), 0.0f, std::sin(angle));
                effects.debris.Add(FlyingPiece{
                    .kind = PieceKind::Sheet,
                    .position = place + direction * random.Generate(0.0f, group.reach),
                    .velocity = direction * random.Generate(group.speed.x, group.speed.y) +
                                glm::vec3(0.0f, random.Generate(group.upwardSpeed.x, group.upwardSpeed.y), 0.0f),
                    .radius = random.Generate(group.radius.x, group.radius.y),
                    .lifeTime = random.Generate(0.8f, 1.6f),
                    .color = glm::vec3(1.0f),
                    .seed = random.Generate(0.0f, 1.0f),
                    .restHeight = Renderer::WaterHeight,
                    .growth = group.growth,
                    .widthShare = random.Generate(0.40f, 0.68f),
                    .delay = random.Generate(0.0f, group.maxDelay),
                });
            }
        }

        // An uneven crown of water, a column in its middle, drops and mist. What falls back ruffles the surface once more, see
        // FlyingDebris::Sink().
        void AddSplash(const Explosion& explosion, const World::GroundMap& ground, ImpactEffects& effects)
        {
            Core::RandomGenerator& random = effects.random;
            const glm::vec2 middle(explosion.place.x, explosion.place.z);
            const glm::vec3 place(middle.x, Renderer::WaterHeight + 0.08f, middle.y);

            AddSheets(place,
                      {.count = 46,
                       .reach = 0.45f,
                       .speed = {1.2f, 3.4f},
                       .upwardSpeed = {1.8f, 5.2f},
                       .radius = {0.15f, 0.24f},
                       .growth = 2.2f},
                      effects);
            AddSheets(place,
                      {.count = 40,
                       .reach = 0.18f,
                       .speed = {0.0f, 0.9f},
                       .upwardSpeed = {2.5f, 8.5f},
                       .radius = {0.20f, 0.32f},
                       .growth = 1.9f,
                       .maxDelay = 0.18f},
                      effects);

            constexpr int DropCount = 110;
            for (int index = 0; index < DropCount; ++index)
                effects.debris.Add(FlyingPiece{
                    .kind = PieceKind::Drop,
                    .position = place + GenerateOffset(random, 0.3f, 0.1f),
                    .velocity = GenerateVelocity(random, explosion, 4.2f, 9.0f),
                    .radius = random.Generate(0.03f, 0.085f),
                    .lifeTime = 3.0f, // It falls into the water earlier
                    .color =
                        glm::mix(glm::vec3(0.22f, 0.60f, 0.68f), glm::vec3(0.80f, 0.92f, 0.94f), random.Generate(0.0f, 1.0f)),
                    .seed = random.Generate(0.0f, 1.0f),
                    .restHeight = Renderer::WaterHeight,
                    .delay = random.Generate(0.0f, 0.10f),
                });

            constexpr int MistCount = 9;
            for (int index = 0; index < MistCount; ++index)
                effects.puffs.Add(FlyingPuff{
                    .position = place + GenerateOffset(random, 0.4f, 1.2f),
                    .velocity = GenerateVelocity(random, explosion, 0.9f, 2.2f),
                    .startRadius = 0.45f,
                    .endRadius = 1.2f,
                    .lifeTime = random.Generate(0.8f, 1.3f),
                    .color = glm::vec3(0.78f, 0.86f, 0.90f),
                    .opacity = 0.28f,
                    .seed = random.Generate(0.0f, 1.0f),
                    .rise = -0.8f,
                    .delay = random.Generate(0.05f, 0.35f),
                });

            constexpr int FoamCount = 16;
            for (int index = 0; index < FoamCount; ++index)
            {
                const float angle = random.Generate(0.0f, FullTurn);
                const glm::vec2 direction(std::cos(angle), std::sin(angle));
                const glm::vec2 start = middle + direction * random.Generate(0.0f, 0.6f);
                const float scale = random.Generate(0.75f, 1.25f);
                effects.marks.Add(MovingMark{
                    .kind = Renderer::SurfaceMark::Kind::Foam,
                    .place = start,
                    .velocity = direction * random.Generate(0.3f, 2.2f),
                    .current = ground.ReadCurrent(start),
                    .startHalfSize = glm::vec2(0.18f * scale),
                    .endHalfSize = glm::vec2(0.46f * scale),
                    .lifeTime = random.Generate(1.4f, 2.6f),
                    .heading = random.Generate(0.0f, FullTurn),
                    .opacity = 0.92f,
                    .seed = random.Generate(0.0f, 1.0f),
                });
            }

            // The hole. Several dents beside each other, so that the wave around it is no clean ring.
            constexpr int DentCount = 9;
            for (int index = 0; index < DentCount; ++index)
                effects.waterMotion.Add(
                    {.place = middle + glm::vec2(random.Generate(-0.55f, 0.55f), random.Generate(-0.55f, 0.55f)),
                     .radius = random.Generate(0.30f, 0.60f),
                     .speed = -random.Generate(2.5f, 6.0f),
                     .foam = 0.25f,
                     .balance = 1.0f});
        }

        // A tank blows up in the water or beside it: columns rise around it, and the water is pressed away to all sides and
        // closes again behind the wave.
        void AddWaterBlast(const glm::vec3& place, const World::GroundMap& ground, ImpactEffects& effects)
        {
            constexpr int ColumnCount = 4;
            constexpr float ColumnDistance = 1.9f; // In meters
            constexpr int PushCount = 44;
            constexpr float Reach = 2.9f;
            constexpr int TicksToClose = 16;

            Core::RandomGenerator& random = effects.random;
            const glm::vec2 middle(place.x, place.z);
            const auto isWater = [&](glm::vec2 point)
            { return ground.ReadWaterDepth(point) > 0.0f && !ground.IsOnBridge(point); };
            const float firstAngle = random.Generate(0.0f, FullTurn);
            for (int index = 0; index < ColumnCount; ++index)
            {
                const float angle =
                    firstAngle + FullTurn * (static_cast<float>(index) + random.Generate(-0.2f, 0.2f)) / ColumnCount;
                const glm::vec2 point = middle + glm::vec2(std::cos(angle), std::sin(angle)) * ColumnDistance;
                if (isWater(point))
                    AddSplash(Explosion{.place = glm::vec3(point.x, Renderer::WaterHeight, point.y)}, ground, effects);
            }

            // Uneven dents that flow together to one large hole.
            for (int index = 0; index < PushCount; ++index)
            {
                const float angle = random.Generate(0.0f, FullTurn);
                const float distance = Reach * std::sqrt(random.Generate(0.0f, 1.0f));
                const glm::vec2 point = middle + glm::vec2(std::cos(angle), std::sin(angle)) * distance;
                if (!isWater(point))
                    continue;

                const float strength = 1.0f - 0.6f * distance / Reach;
                const float radius = random.Generate(0.55f, 0.95f);
                effects.waterMotion.Add(
                    {.place = point, .radius = radius, .speed = -4.5f * strength, .foam = 0.22f * strength, .balance = 0.5f});
                effects.waterMotion.Add({.place = point, .radius = radius, .speed = 3.0f * strength, .balance = 0.5f},
                                        TicksToClose + static_cast<int>(random.Generate(0.0f, 8.0f)));
            }
        }

        // The hit pushes the hull over, away from where the shell has come from.
        void SwayTank(entt::registry& registry, entt::entity tank, const glm::vec3& direction)
        {
            constexpr float KickSpeed = 0.9f; // In radians per second

            const float heading = registry.get<World::Placement>(tank).heading;
            const glm::vec3 forward(-std::sin(heading), 0.0f, -std::cos(heading));
            const glm::vec3 right(std::cos(heading), 0.0f, -std::sin(heading));
            const TankHandling& handling = registry.get<TankDrive>(tank).handling;
            HullTilt& tiltSpeed = registry.get<HullSway>(tank).tiltSpeed;
            tiltSpeed.pitch -= KickSpeed * glm::dot(direction, forward) * handling.pitchSway;
            tiltSpeed.roll -= KickSpeed * glm::dot(direction, right) * handling.rollSway;
        }

        // Many burning lumps of an exploding tank. Lengths are in meters, speeds in meters per second, times in seconds.
        struct LumpGroup
        {
            int count = 0;
            float reach = 0.5f; // Around the middle
            float speed = 1.0f;
            float upwardSpeed = 1.0f;
            float startSize = 0.5f;
            glm::vec2 endSize{1.0f};
            glm::vec2 lifeTime{0.5f};
            float airResistance = 4.0f;
            glm::vec2 delay{0.0f};
        };

        void AddLumps(const Explosion& explosion, const LumpGroup& group, ImpactEffects& effects)
        {
            Core::RandomGenerator& random = effects.random;
            for (int index = 0; index < group.count; ++index)
                effects.glows.Add(FlyingGlow{.kind = GlowKind::Fire,
                                             .position = explosion.place + GenerateOffset(random, group.reach, group.reach) -
                                                         glm::vec3(0.0f, group.reach * 0.5f, 0.0f),
                                             .velocity = GenerateVelocity(random, explosion, group.speed, group.upwardSpeed),
                                             .startSize = group.startSize * random.Generate(0.85f, 1.15f),
                                             .endSize = random.Generate(group.endSize.x, group.endSize.y),
                                             .lifeTime = random.Generate(group.lifeTime.x, group.lifeTime.y),
                                             .airResistance = group.airResistance,
                                             .seed = random.Generate(0.0f, 1.0f),
                                             .delay = random.Generate(group.delay.x, group.delay.y)});
        }

        // In its first moment it hides the whole tank, which becomes a wreck behind it.
        void AddFireball(const Explosion& explosion, ImpactEffects& effects)
        {
            Core::RandomGenerator& random = effects.random;
            effects.glows.Add(FlyingGlow{.kind = GlowKind::Ball,
                                         .position = explosion.place,
                                         .startSize = 5.5f,
                                         .endSize = 6.5f,
                                         .color = glm::vec3(5.5f, 3.4f, 1.5f),
                                         .lifeTime = 0.10f});
            effects.glows.Add(FlyingGlow{.kind = GlowKind::Ball,
                                         .position = explosion.place,
                                         .startSize = 4.2f,
                                         .endSize = 5.4f,
                                         .color = glm::vec3(2.0f, 0.70f, 0.12f),
                                         .opacity = 0.75f,
                                         .lifeTime = 0.50f});

            // The middle, which is large at once.
            AddLumps(explosion,
                     {.count = 20,
                      .reach = 1.25f,
                      .speed = 2.6f,
                      .upwardSpeed = 3.0f,
                      .startSize = 1.35f,
                      .endSize = {1.7f, 2.3f},
                      .lifeTime = {0.40f, 0.75f},
                      .airResistance = 2.5f},
                     effects);
            // What bursts to all sides, and a low ring that runs over the ground.
            AddLumps(explosion,
                     {.count = 30,
                      .reach = 0.8f,
                      .speed = 9.0f,
                      .upwardSpeed = 9.0f,
                      .startSize = 0.60f,
                      .endSize = {1.1f, 1.9f},
                      .lifeTime = {0.40f, 0.90f}},
                     effects);
            AddLumps(Explosion{.place = explosion.place - glm::vec3(0.0f, 0.7f, 0.0f)},
                     {.count = 16,
                      .reach = 0.6f,
                      .speed = 15.0f,
                      .upwardSpeed = 1.0f,
                      .startSize = 0.45f,
                      .endSize = {0.8f, 1.2f},
                      .lifeTime = {0.25f, 0.45f},
                      .airResistance = 5.5f},
                     effects);
            // The hot gas rolls up, and the shells in the tank blow up one after the other.
            AddLumps(Explosion{.place = explosion.place + glm::vec3(0.0f, 1.0f, 0.0f)},
                     {.count = 16,
                      .reach = 0.7f,
                      .speed = 1.6f,
                      .upwardSpeed = 9.0f,
                      .startSize = 0.80f,
                      .endSize = {1.4f, 2.2f},
                      .lifeTime = {0.50f, 0.95f},
                      .airResistance = 2.2f,
                      .delay = {0.06f, 0.32f}},
                     effects);
            AddLumps(explosion,
                     {.count = 12,
                      .reach = 0.7f,
                      .speed = 5.0f,
                      .upwardSpeed = 8.0f,
                      .startSize = 0.45f,
                      .endSize = {0.8f, 1.4f},
                      .lifeTime = {0.30f, 0.60f},
                      .delay = {0.38f, 0.75f}},
                     effects);

            constexpr int SparkCount = 90;
            for (int index = 0; index < SparkCount; ++index)
                effects.glows.Add(FlyingGlow{.kind = GlowKind::Tail,
                                             .position = explosion.place,
                                             .velocity = GenerateVelocity(random, explosion, 13.0f, 12.0f),
                                             .startSize = 0.38f,
                                             .endSize = 0.10f,
                                             .widthShare = 0.12f,
                                             .color = glm::vec3(7.0f, 3.0f, 0.6f),
                                             .lifeTime = random.Generate(0.35f, 1.1f),
                                             .airResistance = 0.8f,
                                             .fall = 9.0f});
            effects.glows.AddLamp(FadingLamp{.lamp = {.position = explosion.place + glm::vec3(0.0f, 1.3f, 0.0f),
                                                      .color = 75.0f * glm::vec3(1.0f, 0.52f, 0.18f)},
                                             .lifeTime = 0.65f});
        }

        // Burning pieces that fly in high arcs and draw their smoke behind them.
        void AddStreamers(const Explosion& explosion, ImpactEffects& effects)
        {
            constexpr int Count = 7;
            constexpr int StepCount = 11;
            constexpr float StepTime = 0.055f; // In seconds
            constexpr float Fall = 11.0f;

            Core::RandomGenerator& random = effects.random;
            for (int index = 0; index < Count; ++index)
            {
                const float angle = (static_cast<float>(index) + random.Generate(-0.35f, 0.35f)) * FullTurn / Count;
                const float speed = random.Generate(4.5f, 8.0f);
                const glm::vec3 velocity(std::cos(angle) * speed, random.Generate(4.5f, 8.0f), std::sin(angle) * speed);
                for (int step = 1; step <= StepCount; ++step)
                {
                    const float time = static_cast<float>(step) * StepTime;
                    const float way = static_cast<float>(step) / static_cast<float>(StepCount);
                    const glm::vec3 position =
                        explosion.place + velocity * time - glm::vec3(0.0f, Fall * time * time * 0.5f, 0.0f);
                    if (position.y < explosion.place.y - 1.0f)
                        break;

                    effects.glows.Add(FlyingGlow{.kind = GlowKind::Fire,
                                                 .position = position,
                                                 .velocity = velocity * 0.15f,
                                                 .startSize = glm::mix(0.34f, 0.16f, way),
                                                 .endSize = glm::mix(0.46f, 0.20f, way),
                                                 .lifeTime = 0.16f,
                                                 .seed = random.Generate(0.0f, 1.0f),
                                                 .delay = time});
                    effects.puffs.Add(FlyingPuff{
                        .position = position,
                        .velocity = velocity * 0.06f,
                        .startRadius = glm::mix(0.26f, 0.12f, way),
                        .endRadius = glm::mix(0.62f, 0.34f, way),
                        .lifeTime = random.Generate(0.9f, 1.5f),
                        .color = glm::vec3(0.060f, 0.056f, 0.053f),
                        .opacity = glm::mix(0.62f, 0.38f, way),
                        .seed = random.Generate(0.0f, 1.0f),
                        .rise = 0.8f,
                        .delay = time,
                    });
                }
            }
        }

        void AddTankPieces(const Explosion& explosion, const glm::vec3& paintColor, ImpactEffects& effects)
        {
            AddPieces(explosion,
                      {.kind = PieceKind::Chip,
                       .count = 30,
                       .radius = {0.07f, 0.17f},
                       .speed = 6.5f,
                       .upwardSpeed = 9.5f,
                       .lifeTime = {1.8f, 3.2f},
                       .color = paintColor},
                      effects);
            AddPieces(explosion,
                      {.kind = PieceKind::Chip,
                       .count = 40,
                       .radius = {0.08f, 0.24f},
                       .speed = 7.5f,
                       .upwardSpeed = 10.0f,
                       .lifeTime = {1.8f, 3.2f},
                       .color = glm::vec3(0.090f, 0.085f, 0.085f),
                       .heat = 1.0f},
                      effects);
        }

        // A black cloud that follows the fire up, and a ring of dust on the ground.
        void AddTankSmoke(const Explosion& explosion, const glm::vec3& dustColor, ImpactEffects& effects)
        {
            constexpr int SmokeCount = 26;
            constexpr int DustCount = 20;

            Core::RandomGenerator& random = effects.random;
            for (int index = 0; index < SmokeCount; ++index)
            {
                const float scale = random.Generate(0.8f, 1.3f);
                effects.puffs.Add(FlyingPuff{
                    .position = explosion.place + GenerateOffset(random, 0.9f, 1.6f),
                    .velocity = GenerateVelocity(random, explosion, 3.2f, 6.5f),
                    .startRadius = 0.65f * scale,
                    .endRadius = 2.0f * scale,
                    .lifeTime = 2.6f * random.Generate(0.75f, 1.25f),
                    .color = glm::vec3(0.050f, 0.047f, 0.045f) * random.Generate(0.85f, 1.4f),
                    .opacity = 0.76f,
                    .seed = random.Generate(0.0f, 1.0f),
                    .rise = 2.2f,
                    .delay = random.Generate(0.14f, 0.55f),
                });
            }

            for (int index = 0; index < DustCount; ++index)
            {
                const float angle = (static_cast<float>(index) + random.Generate(-0.4f, 0.4f)) * FullTurn / DustCount;
                const glm::vec3 direction(std::cos(angle), 0.0f, std::sin(angle));
                effects.puffs.Add(FlyingPuff{
                    .position = explosion.place + direction * 1.2f - glm::vec3(0.0f, 0.9f, 0.0f),
                    .velocity = direction * random.Generate(8.0f, 12.0f) + glm::vec3(0.0f, random.Generate(0.3f, 1.2f), 0.0f),
                    .startRadius = 0.35f,
                    .endRadius = random.Generate(0.9f, 1.4f),
                    .lifeTime = random.Generate(0.8f, 1.3f),
                    .color = dustColor * random.Generate(0.85f, 1.1f),
                    .opacity = 0.42f,
                    .seed = random.Generate(0.0f, 1.0f),
                    .delay = random.Generate(0.0f, 0.05f),
                });
            }
        }
    }

    Material FindGroundMaterial(const World::GroundMap& ground, glm::vec2 place)
    {
        if (ground.IsOnBridge(place))
            return Material::Wood;
        if (ground.ReadWaterDepth(place) > 0.0f)
            return Material::Water;

        const World::GroundShares shares = ground.Read(place);
        if (shares.sand > 0.5f)
            return Material::Sand;
        if (shares.stubble > 0.5f)
            return Material::Straw;

        return shares.dirt > 0.5f ? Material::Earth : Material::Meadow;
    }

    void AddShellImpact(entt::registry& registry, const ShellHit& hit, const World::GroundMap& ground, ImpactEffects& effects)
    {
        const glm::vec2 place(hit.position.x, hit.position.z);
        const entt::entity thing = FindSolid(registry, hit.body);
        const bool isGround = thing == entt::null;
        const Material material = isGround ? FindGroundMaterial(ground, place) : registry.get<Solid>(thing).material;

        Explosion explosion{.place = hit.position};
        if (isGround)
            explosion.place.y = ground.ReadDrivingHeight(place);
        else
            explosion.outside = glm::normalize(hit.side * 2.0f - hit.direction);

        effects.waves.Add(place, 1.0f);
        if (material == Material::Water)
        {
            AddSplash(explosion, ground, effects);
            return;
        }

        AddFire(explosion, material, effects);
        AddMaterialPieces(explosion, material, effects);
        AddSmoke(explosion, GetMaterialDust(material, ground.Read(place)), effects);
        if (isGround && !ground.IsOnBridge(place))
            AddBurntSpot(explosion, material, effects);

        if (!isGround && registry.all_of<HullSway, TankDrive>(thing))
        {
            SwayTank(registry, thing, hit.direction);
            AddPieces(explosion,
                      {.kind = PieceKind::Chip,
                       .count = 14,
                       .radius = {0.05f, 0.11f},
                       .speed = 3.2f,
                       .upwardSpeed = 4.5f,
                       .lifeTime = {1.3f, 2.4f},
                       .color = registry.get<World::Appearance>(thing).paintColor},
                      effects);
        }
    }

    void AddTankExplosion(const glm::vec3& place, const glm::vec3& paintColor, const World::GroundMap& ground,
                          ImpactEffects& effects)
    {
        constexpr float BlastPower = 2.4f;
        constexpr float Height = 1.2f; // Of its middle, in meters

        const glm::vec2 groundPlace(place.x, place.z);
        const Explosion explosion{.place = glm::vec3(place.x, ground.ReadDrivingHeight(groundPlace) + Height, place.z)};
        effects.waves.Add(groundPlace, BlastPower);
        AddFireball(explosion, effects);
        AddStreamers(explosion, effects);
        AddTankPieces(explosion, paintColor, effects);
        AddWaterBlast(place, ground, effects);

        constexpr glm::vec3 SprayColor(0.78f, 0.86f, 0.90f);
        const Material material = FindGroundMaterial(ground, groundPlace);
        AddTankSmoke(explosion, material == Material::Water ? SprayColor : GetDust(ground.Read(groundPlace)).color, effects);

        if (!ground.IsOnBridge(groundPlace) && material != Material::Water)
        {
            constexpr float SpotRadius = 2.5f;
            effects.prints.push_back(Renderer::TrackPrint{.middle = groundPlace,
                                                          .halfWidth = SpotRadius,
                                                          .halfLength = SpotRadius,
                                                          .burn = 1.0f,
                                                          .seed = effects.random.Generate(0.0f, 1.0f)});
        }
    }
}
