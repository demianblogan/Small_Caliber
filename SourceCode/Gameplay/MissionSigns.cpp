#include "Gameplay/MissionSigns.h"

#include "Gameplay/Breakables.h"
#include "Gameplay/Player.h"
#include "Gameplay/Solid.h"
#include "Gameplay/TankRig.h"
#include "World/Components.h"
#include "World/SceneObjects.h"

#include <glm/common.hpp>
#include <glm/geometric.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/trigonometric.hpp>
#include <glm/vec4.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>

namespace SmallCaliber::Gameplay
{
    namespace
    {
        // In linear numbers.
        constexpr glm::vec3 PlaceColor(0.25f, 1.0f, 0.22f);
        constexpr glm::vec3 CrateColor(1.0f, 0.78f, 0.12f);

        constexpr float FlightTime = 0.62f; // Of a crate into the tank, in seconds

        struct Box
        {
            glm::vec3 middle{0.0f};
            std::array<glm::vec3, 3> halfAxes{};
        };

        // The steel box in the axes of its node, which are turned together with it. The model has these measures, see
        // MakeSupplyCrate() in Tools/Props/MakeProps.py.
        Box GetCrateBox()
        {
            constexpr glm::vec3 HalfSize(0.69f, 0.5125f, 0.56f);

            return Box{.middle = glm::vec3(-1.432f, HalfSize.y, 0.15f),
                       .halfAxes = {glm::vec3(HalfSize.x, 0.0f, 0.0f), glm::vec3(0.0f, HalfSize.y, 0.0f),
                                    glm::vec3(0.0f, 0.0f, HalfSize.z)}};
        }

        glm::vec3 MakeWhiter(const glm::vec3& color, float share)
        {
            return glm::mix(color, glm::vec3(1.0f), share);
        }

        glm::mat4 CreateTransform(const World::Placement& placement)
        {
            return glm::scale(glm::rotate(glm::translate(glm::mat4(1.0f), placement.position), placement.heading,
                                          glm::vec3(0.0f, 1.0f, 0.0f)),
                              placement.scale);
        }

        // From the axes of the node to the world, as the crate lies now: an explosion may have thrown it.
        glm::mat4 FindCrate(const entt::registry& registry, entt::entity crate)
        {
            const std::size_t node = registry.get<SupplyCrate>(crate).node;
            const glm::mat4 transform = CreateTransform(registry.get<World::Placement>(crate));
            if (const World::Pose* pose = registry.try_get<World::Pose>(crate);
                pose != nullptr && node < pose->nodeTransforms.size())
                return transform * pose->nodeTransforms[node];

            return transform * registry.get<Breakable>(crate).pieces[node].part.transform;
        }

        // Null if there is no crate.
        entt::entity FindNearestCrate(const entt::registry& registry, const Mission& mission)
        {
            entt::entity nearest = entt::null;
            float nearestDistance = mission.radius;
            for (const auto [entity, crate, placement] : registry.view<const SupplyCrate, const World::Placement>().each())
            {
                const float distance = glm::distance(glm::vec2(placement.position.x, placement.position.z), mission.place);
                if (distance > nearestDistance)
                    continue;

                nearest = entity;
                nearestDistance = distance;
            }

            return nearest;
        }

        entt::entity FindNearestPlayer(const entt::registry& registry, const glm::vec3& place)
        {
            entt::entity nearest = entt::null;
            float nearestDistance = std::numeric_limits<float>::max();
            for (const auto [tank, player, placement] : registry.view<const Player, const World::Placement>().each())
            {
                const float distance = glm::distance(placement.position, place);
                if (distance >= nearestDistance)
                    continue;

                nearest = tank;
                nearestDistance = distance;
            }

            return nearest;
        }

        void SetTargetActive(const entt::registry& registry, entt::entity crate, Physics::PhysicsWorld& physics, bool isActive)
        {
            if (const Solid* solid = registry.try_get<const Solid>(crate); solid != nullptr)
                for (const Physics::BodyHandle body : solid->bodies)
                    physics.SetObstacleActive(body, isActive);
        }

        // Sparks that fly out of the tank, and a light on everything around it.
        void AddFlash(const glm::vec3& position, const glm::vec3& color, float reach, float rise,
                      Core::RandomGenerator& random, FlyingGlows& glows)
        {
            constexpr int SparkCount = 28;
            constexpr float AirResistance = 2.8f;
            constexpr float LampHeight = 2.5f; // In meters
            constexpr float LampStrength = 9.0f;

            for (int index = 0; index < SparkCount; ++index)
            {
                const float angle = random.Generate(0.0f, glm::radians(360.0f));
                const float speed = reach * AirResistance * random.Generate(0.35f, 1.2f);
                const float upwardSpeed = rise * AirResistance * random.Generate(0.4f, 1.2f);
                glows.Add(FlyingGlow{.position = position,
                                     .velocity = glm::vec3(std::cos(angle) * speed, upwardSpeed, std::sin(angle) * speed),
                                     .startSize = 0.15f,
                                     .endSize = 0.05f,
                                     .color = MakeWhiter(color, 0.1f) * 2.5f,
                                     .lifeTime = random.Generate(0.55f, 1.3f),
                                     .airResistance = AirResistance});
            }
            glows.AddLamp(
                FadingLamp{.lamp = {.position = position + glm::vec3(0.0f, LampHeight, 0.0f), .color = color * LampStrength},
                           .lifeTime = 0.7f});
        }

        // The circle, and the ring that rises from it again and again and is gone at once.
        void AddCircle(const glm::vec3& place, float radius, double time, Renderer::Scene& scene)
        {
            constexpr double Period = 2.2; // In seconds
            constexpr float RiseTime = 1.15f;
            constexpr float RiseHeight = 1.8f; // In meters

            const auto seconds = static_cast<float>(std::fmod(time, 3600.0));
            const float breath = 0.88f + 0.12f * std::sin(seconds * 2.0f);
            scene.beacons.push_back(Renderer::Beacon{
                .position = place, .radius = radius, .color = PlaceColor, .opacity = breath, .width = 0.15f, .fill = 0.2f});

            const float way = static_cast<float>(std::fmod(time, Period)) / RiseTime;
            if (way >= 1.0f)
                return;

            scene.beacons.push_back(Renderer::Beacon{
                .position = place + glm::vec3(0.0f, RiseHeight * (1.0f - std::pow(1.0f - way, 1.7f)), 0.0f),
                .radius = radius,
                .color = MakeWhiter(PlaceColor, 0.05f),
                .opacity = glm::smoothstep(0.0f, 0.08f, way),
                .width = 0.13f + 0.16f * way,
                .time = seconds * 1.5f,
                .tear = way,
            });
        }

        // A player has come: the circle flashes and goes out, rings fly up one after another, and a wall of light stands for a
        // moment.
        void AddColumnOfLight(const glm::vec3& place, float radius, float age, Renderer::Scene& scene)
        {
            constexpr int RingCount = 4;
            constexpr float RingGap = 0.13f; // In seconds
            constexpr float RingTime = 0.95f;
            constexpr float RingHeight = 7.5f; // In meters
            constexpr float WallHeight = 7.0f;
            constexpr float WallTime = 1.3f;
            constexpr int WallPieceCount = 64;

            const float flash = std::exp(-age * 4.0f);
            if (const float rest = 1.0f - glm::smoothstep(0.15f, 0.75f, age); rest > 0.0f)
                scene.beacons.push_back(Renderer::Beacon{.position = place,
                                                         .radius = radius,
                                                         .color = MakeWhiter(PlaceColor, flash * 0.25f),
                                                         .opacity = rest * (0.95f + flash * 0.8f),
                                                         .width = 0.15f,
                                                         .fill = 0.2f + flash * 0.1f});

            for (int ring = 0; ring < RingCount; ++ring)
            {
                const float way = (age - static_cast<float>(ring) * RingGap) / RingTime;
                if (way < 0.0f || way >= 1.0f)
                    continue;

                const float height = RingHeight * (1.0f - (1.0f - way) * (1.0f - way));
                scene.beacons.push_back(Renderer::Beacon{.position = place + glm::vec3(0.0f, height, 0.0f),
                                                         .radius = radius,
                                                         .color = MakeWhiter(PlaceColor, 0.08f),
                                                         .opacity = 0.9f * std::pow(1.0f - way, 1.3f),
                                                         .width = 0.16f});
            }

            const float wall = glm::smoothstep(0.0f, 0.12f, age) * (1.0f - glm::smoothstep(0.3f, WallTime, age));
            if (wall <= 0.0f)
                return;

            constexpr float Step = glm::radians(360.0f) / static_cast<float>(WallPieceCount);
            for (int piece = 0; piece < WallPieceCount; ++piece)
                scene.beacons.push_back(Renderer::Beacon{.position = place,
                                                         .radius = radius,
                                                         .color = MakeWhiter(PlaceColor, 0.05f),
                                                         .opacity = 0.32f * wall,
                                                         .kind = Renderer::Beacon::Kind::Wall,
                                                         .height = WallHeight,
                                                         .startAngle = static_cast<float>(piece) * Step,
                                                         .endAngle = static_cast<float>(piece + 1) * Step,
                                                         .time = age});
        }

        Renderer::Beacon CreateOutline(const Box& box, const glm::mat4& transform)
        {
            Renderer::Beacon outline{.position = glm::vec3(transform * glm::vec4(box.middle, 1.0f)),
                                     .color = CrateColor,
                                     .kind = Renderer::Beacon::Kind::Outline};
            for (std::size_t axis = 0; axis < box.halfAxes.size(); ++axis)
                outline.halfAxes[axis] = transform * glm::vec4(box.halfAxes[axis], 0.0f);

            return outline;
        }

        // In an arc into the tank: the crate turns and becomes smaller on its way.
        glm::mat4 CalculateFlight(const glm::mat4& start, const glm::vec3& tankPosition, float age)
        {
            constexpr float ArcHeight = 3.0f;    // In meters
            constexpr float TargetHeight = 1.0f; // Above the ground, inside of the tank
            constexpr float EndScale = 0.3f;
            constexpr float Turn = 0.9f; // In radians

            const float way = glm::smoothstep(0.0f, FlightTime, age);
            const float arc = 4.0f * way * (1.0f - way);
            const float scale = glm::mix(1.0f, EndScale, way * way) * (1.0f + 0.3f * std::sin(way * glm::radians(180.0f)));
            const glm::vec3 middle(start * glm::vec4(GetCrateBox().middle, 1.0f));
            const glm::vec3 position = glm::mix(middle, tankPosition + glm::vec3(0.0f, TargetHeight, 0.0f), way) +
                                       glm::vec3(0.0f, ArcHeight * arc, 0.0f);

            glm::mat4 flight = glm::translate(glm::mat4(1.0f), position);
            flight = glm::rotate(flight, Turn * way, glm::vec3(0.0f, 1.0f, 0.0f));
            flight = glm::scale(flight, glm::vec3(scale));

            return glm::translate(flight, -middle) * start;
        }

        // The tank shines after it has taken a crate.
        void AddTankGlow(const entt::registry& registry, entt::entity tank, float age, float interpolationFactor,
                         Renderer::Scene& scene)
        {
            constexpr float GlowTime = 1.6f; // In seconds

            if (age > GlowTime || !registry.valid(tank) || !registry.all_of<Player, TankRig>(tank))
                return;

            const TankRig& rig = registry.get<TankRig>(tank);
            const glm::vec3 halfSize = glm::vec3(rig.hullSize.x, rig.muzzleHeight, rig.hullSize.y) * 0.5f;
            const Box hull{.middle = glm::vec3(0.0f, halfSize.y, 0.0f),
                           .halfAxes = {glm::vec3(halfSize.x, 0.0f, 0.0f), glm::vec3(0.0f, halfSize.y, 0.0f),
                                        glm::vec3(0.0f, 0.0f, halfSize.z)}};
            Renderer::Beacon glow =
                CreateOutline(hull, CreateTransform(World::InterpolatePlacement(registry, tank, interpolationFactor)));
            glow.opacity = 1.3f * std::exp(-age * 2.8f) * (1.0f - glm::smoothstep(GlowTime * 0.6f, GlowTime, age));
            glow.width = 0.3f;
            glow.fill = 0.25f;
            scene.beacons.push_back(glow);
        }
    }

    MissionSigns::MissionSigns(std::span<const Mission> missions, const entt::registry& registry,
                               const World::GroundMap& ground)
    {
        for (std::size_t index = 0; index < missions.size(); ++index)
        {
            const Mission& mission = missions[index];
            if (mission.type == MissionType::ReachPlace)
                m_signs.push_back(Sign{.mission = index,
                                       .place = glm::vec3(mission.place.x, ground.ReadHeight(mission.place), mission.place.y),
                                       .radius = mission.radius,
                                       .crate = FindNearestCrate(registry, mission)});
        }
    }

    void MissionSigns::Update(std::span<const MissionState> states, entt::registry& registry, Physics::PhysicsWorld& physics,
                              float seconds, Core::RandomGenerator& random, FlyingGlows& glows)
    {
        for (Sign& sign : m_signs)
        {
            const MissionState& state = states[sign.mission];
            const bool isCircle = sign.crate == entt::null;
            sign.isShown = state.result == MissionResult::Open && state.isReachable;

            if (registry.valid(sign.tank) && registry.all_of<Player>(sign.tank))
                sign.tankPosition = registry.get<World::Placement>(sign.tank).position;
            if (sign.isReached)
            {
                sign.previousAge = sign.age;
                sign.age += seconds;
                if (!isCircle && sign.previousAge < FlightTime && sign.age >= FlightTime)
                    AddFlash(sign.tankPosition + glm::vec3(0.0f, 1.0f, 0.0f), CrateColor, 2.2f, 1.6f, random, glows);
                continue;
            }
            if (state.result != MissionResult::Done)
                continue;

            sign.isReached = true;
            sign.tank = FindNearestPlayer(registry, sign.place);
            sign.tankPosition = sign.tank != entt::null ? registry.get<World::Placement>(sign.tank).position : sign.place;
            if (isCircle)
            {
                AddFlash(sign.tankPosition + glm::vec3(0.0f, 1.0f, 0.0f), PlaceColor, 4.5f, 4.0f, random, glows);
                continue;
            }

            sign.crateStart = FindCrate(registry, sign.crate);
            registry.emplace_or_replace<World::Pose>(sign.crate);
            SetTargetActive(registry, sign.crate, physics, false);
        }
    }

    void MissionSigns::Reset(entt::registry& registry, Physics::PhysicsWorld& physics)
    {
        for (Sign& sign : m_signs)
        {
            if (sign.isReached && sign.crate != entt::null)
            {
                registry.remove<World::Pose>(sign.crate);
                SetTargetActive(registry, sign.crate, physics, true);
            }
            sign = Sign{.mission = sign.mission, .place = sign.place, .radius = sign.radius, .crate = sign.crate};
        }
    }

    bool MissionSigns::HasCrate(std::size_t mission) const
    {
        return std::ranges::any_of(m_signs, [mission](const Sign& sign)
                                   { return sign.mission == mission && sign.crate != entt::null; });
    }

    void MissionSigns::Pose(entt::registry& registry, float interpolationFactor) const
    {
        for (const Sign& sign : m_signs)
        {
            if (!sign.isReached || sign.crate == entt::null)
                continue;

            // A crate that is in the tank waits below the ground.
            constexpr glm::vec3 HiddenShift(0.0f, -20.0f, 0.0f);
            const float age = glm::mix(sign.previousAge, sign.age, interpolationFactor);
            glm::vec3 tankPosition = sign.tankPosition;
            if (registry.valid(sign.tank) && registry.all_of<Player>(sign.tank))
                tankPosition = World::InterpolatePlacement(registry, sign.tank, interpolationFactor).position;
            const glm::mat4 flight = age < FlightTime ? CalculateFlight(sign.crateStart, tankPosition, age)
                                                      : glm::translate(glm::mat4(1.0f), HiddenShift) * sign.crateStart;

            World::Pose& pose = registry.get<World::Pose>(sign.crate);
            const std::size_t node = registry.get<SupplyCrate>(sign.crate).node;
            if (node < pose.nodeTransforms.size())
                pose.nodeTransforms[node] = glm::inverse(CreateTransform(registry.get<World::Placement>(sign.crate))) * flight;
        }
    }

    void MissionSigns::Collect(const entt::registry& registry, float interpolationFactor, Renderer::Scene& scene) const
    {
        scene.beacons.clear();
        for (const Sign& sign : m_signs)
        {
            const float age = glm::mix(sign.previousAge, sign.age, interpolationFactor);
            if (sign.crate == entt::null)
            {
                if (sign.isReached)
                    AddColumnOfLight(sign.place, sign.radius, age, scene);
                else if (sign.isShown)
                    AddCircle(sign.place, sign.radius, scene.time, scene);
                continue;
            }

            if (sign.isReached && age >= FlightTime)
                AddTankGlow(registry, sign.tank, age - FlightTime, interpolationFactor, scene);
            else if (sign.isReached || sign.isShown)
            {
                const auto seconds = static_cast<float>(std::fmod(scene.time, 3600.0));
                Renderer::Beacon outline = CreateOutline(GetCrateBox(), FindCrate(registry, sign.crate));
                outline.opacity =
                    (0.8f + 0.2f * std::sin(seconds * 2.6f)) * (sign.isReached ? 1.0f + 0.8f * std::exp(-age * 5.0f) : 1.0f);
                outline.width = 0.2f;
                outline.line = 1.0f;
                scene.beacons.push_back(outline);
            }
        }
    }
}
