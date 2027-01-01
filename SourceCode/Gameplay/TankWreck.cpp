#include "Gameplay/TankWreck.h"

#include "Core/Math/Angle.h"
#include "Gameplay/DrivingObstacle.h"
#include "Gameplay/Fires.h"
#include "Gameplay/GroundShapes.h"
#include "Gameplay/HullSway.h"
#include "Gameplay/LooseParts.h"
#include "Gameplay/Props.h"
#include "Gameplay/Solid.h"
#include "Gameplay/TankDamage.h"
#include "Gameplay/TankDriving.h"
#include "Gameplay/TankStance.h"
#include "Gameplay/TankTurret.h"
#include "World/SceneObjects.h"

#include <glm/common.hpp>
#include <glm/ext/matrix_transform.hpp>
#include <glm/geometric.hpp>
#include <glm/mat3x3.hpp>
#include <glm/mat4x4.hpp>
#include <glm/matrix.hpp>
#include <glm/trigonometric.hpp>
#include <glm/vec2.hpp>
#include <glm/vec4.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <limits>
#include <utility>

namespace SmallCaliber::Gameplay
{
    namespace
    {
        constexpr glm::vec3 RightAxis(1.0f, 0.0f, 0.0f);
        constexpr glm::vec3 VerticalAxis(0.0f, 1.0f, 0.0f);
        constexpr glm::vec3 BackwardsAxis(0.0f, 0.0f, 1.0f);

        // All times are in seconds.
        constexpr float FlightTime = 1.2f; // Of the turret
        constexpr float HopTime = 0.34f;
        constexpr float TurnOverTime = 0.90f;
        constexpr float SlideTime = 0.45f; // On the roof, after turning over
        constexpr float RockingTime = 1.4f;
        constexpr float RollingTime = 1.2f;
        constexpr float CollapseTime = 0.45f;
        constexpr float LinkFallTime = 0.35f;
        constexpr float LinkSpreadTime = 0.75f; // From the first link to the last one
        constexpr float BurnTime = 3.5f;        // Until the paint has burnt away

        glm::vec3 GetForward(float heading)
        {
            return glm::vec3(-std::sin(heading), 0.0f, -std::cos(heading));
        }

        glm::vec3 GetRight(float heading)
        {
            return glm::vec3(std::cos(heading), 0.0f, -std::sin(heading));
        }

        float ReadGround(const World::GroundMap& ground, const glm::vec3& position)
        {
            return ground.ReadDrivingHeight(glm::vec2(position.x, position.z));
        }

        // Falls faster and faster, like everything that loses its hold.
        float CalculateFall(float way)
        {
            const float limited = glm::clamp(way, 0.0f, 1.0f);

            return limited * limited;
        }

        glm::mat4 CreateTransform(const glm::vec3& position, const glm::quat& rotation)
        {
            return glm::translate(glm::mat4(1.0f), position) * glm::mat4_cast(rotation);
        }

        // Which side of the tank looks to where the shell has come from: 1 for the right one, -1 for the left one.
        float FindHitSide(float heading, const glm::vec3& shellDirection)
        {
            return glm::dot(shellDirection, GetRight(heading)) < 0.0f ? 1.0f : -1.0f;
        }

        // How far the way is free, in meters. Something as wide as this moves on it.
        float FindFreeWay(const Physics::PhysicsWorld& physics, Physics::BodyHandle own, const glm::vec3& from,
                          const glm::vec3& direction, float length, float room, float halfWidth)
        {
            constexpr float Step = 0.25f;

            const glm::vec3 side(-direction.z, 0.0f, direction.x);
            const auto isFree = [&](float way)
            {
                return std::ranges::none_of(std::array{-halfWidth, 0.0f, halfWidth},
                                            [&](float offset)
                                            {
                                                const glm::vec3 start = from + side * offset;
                                                const glm::vec3 end = start + direction * way;

                                                return physics.FindObstacle(start, end).has_value() ||
                                                       physics.FindHit(start, end, own).has_value();
                                            });
            };

            float free = 0.0f;
            while (free + Step <= length && isFree(free + Step + room))
                free += Step;

            return free;
        }

        // The turret comes to rest as it has sat on the hull, flat on the ground, but never quite straight.
        TankWreck::Flight PlanTurretFlight(const TankRig& rig, const glm::mat4& start, const glm::vec3& direction,
                                           float length, const World::GroundMap& ground, Core::RandomGenerator& random)
        {
            constexpr float Sinking = 0.03f; // Into the earth, in meters

            TankWreck::Flight flight{.start = glm::vec3(start[3]),
                                     .startRotation = glm::normalize(glm::quat_cast(glm::mat3(start)))};
            const float heading = std::atan2(-direction.x, -direction.z) + random.Generate(-1.2f, 1.2f);
            flight.endRotation = glm::angleAxis(heading, VerticalAxis) *
                                 glm::angleAxis(glm::radians(random.Generate(-4.0f, -1.0f)), RightAxis) *
                                 glm::angleAxis(glm::radians(random.Generate(-3.0f, 3.0f)), BackwardsAxis);

            float lowest = std::numeric_limits<float>::max();
            const glm::mat3 axes = glm::mat3_cast(flight.endRotation);
            for (const TankShape::Armor& armor : rig.shape->armor)
                if (armor.node == rig.turret)
                    for (const TankShape::Triangle& triangle : armor.triangles)
                        for (const glm::vec3& corner : triangle)
                            lowest = std::min(lowest, (axes * corner).y);

            flight.end = flight.start + direction * length;
            flight.end.y = ReadGround(ground, flight.end) - lowest - Sinking;

            return flight;
        }

        // The track comes off the wheels while the tank rolls on, and lies flat where the wheels have left it.
        void PlanLinks(const entt::registry& registry, entt::entity tank, const World::GroundMap& ground,
                       Core::RandomGenerator& random, TankWreck& wreck)
        {
            constexpr float Thickness = 0.02f; // It lies on the grass and not in it, in meters

            const TankRig& rig = registry.get<TankRig>(tank);
            const std::vector<glm::mat4>& pose = registry.get<World::Pose>(tank).nodeTransforms;
            const TankRig::Track& track = rig.tracks[wreck.brokenSide];
            const glm::mat4 transform = World::CalculateTransform(registry, tank, 1.0f);

            // From the front of the part that lies on the ground, backwards below the wheels and then over them.
            const auto isInFront = [&](const TankRig::LinkPlace& a, const TankRig::LinkPlace& b)
            {
                constexpr float Tolerance = 0.02f;
                const float lowest =
                    std::ranges::min(track.places, {}, [](const auto& place) { return place.position.y; }).position.y;
                const bool isLowA = a.position.y < lowest + Tolerance;
                const bool isLowB = b.position.y < lowest + Tolerance;

                return isLowA != isLowB ? isLowA : a.position.z < b.position.z;
            };
            const auto first =
                static_cast<std::size_t>(std::ranges::min_element(track.places, isInFront) - track.places.begin());

            const std::size_t count = track.links.size();
            const float steps = wreck.distances[wreck.brokenSide] / track.linkLength;
            const auto fullSteps = static_cast<std::ptrdiff_t>(std::floor(steps));
            const float seed = random.Generate(0.0f, 10.0f);
            const float bend = random.Generate(-0.05f, 0.05f);
            for (std::size_t number = 0; number < count; ++number)
            {
                // The link that lies at this place now.
                const auto signedCount = static_cast<std::ptrdiff_t>(count);
                const std::ptrdiff_t index = (static_cast<std::ptrdiff_t>(first + number) - fullSteps) % signedCount;
                const std::size_t node = track.links[static_cast<std::size_t>(index < 0 ? index + signedCount : index)];

                const float distance = static_cast<float>(number) * track.linkLength;
                const float aside = bend * distance * distance * 0.35f + 0.07f * std::sin(distance * 1.7f + seed);
                const float turn = bend * distance * 0.7f + 0.12f * std::cos(distance * 1.7f + seed);
                const TankRig::LinkPlace& place = track.places[first];
                glm::vec3 end = wreck.position + GetRight(wreck.heading) * (place.position.x + aside) -
                                GetForward(wreck.heading) * (place.position.z + distance);
                end.y = ReadGround(ground, end) + place.position.y + Thickness;

                const glm::mat4 start = transform * pose[node];
                wreck.linkNodes.push_back(node);
                wreck.links.push_back(TankWreck::Flight{
                    .start = glm::vec3(start[3]),
                    .startRotation = glm::normalize(glm::quat_cast(glm::mat3(start))),
                    .end = end,
                    .endRotation = glm::angleAxis(wreck.heading + turn, VerticalAxis) * glm::angleAxis(place.angle, RightAxis),
                });
            }
        }

        // A point on top of the armor, as a place for a fire.
        ArmorPlace FindTop(const TankRig& rig, const std::vector<glm::mat4>& pose, float x, float z)
        {
            constexpr float High = 5.0f;

            return FindArmorPlace(*rig.shape, pose, glm::vec3(x, High, z), -VerticalAxis);
        }

        ArmorPlace FindBottom(const TankRig& rig, const std::vector<glm::mat4>& pose, float x, float z)
        {
            constexpr float Low = -5.0f;

            return FindArmorPlace(*rig.shape, pose, glm::vec3(x, Low, z), VerticalAxis);
        }

        struct FireSize
        {
            float height = 1.0f;
            float radius = 0.3f;
            float delay = 0.0f;
        };

        // What burns in a wreck, and the torn and burnt metal out of which the flames come.
        struct WreckFires
        {
            Burning burning;
            std::vector<Renderer::HitMark> holes;
        };

        void AddFire(const ArmorPlace& place, const FireSize& size, Core::RandomGenerator& random, WreckFires& fires)
        {
            // Together with the delay. The last smoke needs about two more seconds until it has gone.
            constexpr float FlameTime = 3.0f;
            constexpr float SmokeTime = 1.0f;

            const float strongTime = random.Generate(1.2f, 1.5f);
            fires.burning.fires.push_back(Fire{
                .node = place.node,
                .place = place.position,
                .height = size.height * random.Generate(0.9f, 1.1f),
                .radius = size.radius,
                .strongTime = strongTime,
                .weakTime = FlameTime - size.delay - strongTime,
                .smokeTime = SmokeTime,
                .delay = size.delay,
                .seed = random.Generate(0.0f, 1.0f),
            });
        }

        // The metal is torn as wide as the foot of the flame, and the soot reaches farther.
        void AddBurningHole(const ArmorPlace& place, const FireSize& size, Core::RandomGenerator& random, WreckFires& fires)
        {
            constexpr float HoleShare = 0.62f; // Of the radius of the flame

            AddFire(place, size, random, fires);
            fires.holes.push_back(Renderer::HitMark{.position = place.position,
                                                    .radius = size.radius * HoleShare * random.Generate(0.9f, 1.1f),
                                                    .node = static_cast<std::uint32_t>(place.node),
                                                    .seed = random.Generate(0.0f, 1.0f),
                                                    .burnt = 1.0f});
        }

        WreckFires CreateFires(const TankRig& rig, const std::vector<glm::mat4>& pose, WreckKind kind,
                               Core::RandomGenerator& random)
        {
            const float engineX = rig.hullSize.x * 0.24f;
            const float engineZ = rig.hullSize.y * 0.35f;
            const ArmorPlace leftEngine = FindTop(rig, pose, -engineX, engineZ);
            const ArmorPlace rightEngine = FindTop(rig, pose, engineX, engineZ);

            WreckFires fires;
            switch (kind)
            {
                case WreckKind::LostTurret:
                {
                    constexpr float FloorShare = 0.58f; // Of the height of the roof
                    const auto middle = glm::vec3(rig.restTransforms[rig.turret][3]);
                    const ArmorPlace inside{.node = rig.hull,
                                            .position = glm::vec3(middle.x, middle.y * FloorShare, middle.z)};
                    AddFire(inside, {.height = 3.6f, .radius = 0.62f}, random, fires);
                    AddBurningHole(rightEngine, {.height = 1.7f, .radius = 0.36f, .delay = 0.8f}, random, fires);
                    break;
                }
                case WreckKind::BurntOut:
                {
                    ArmorPlace hatch{.node = rig.turret, .position = glm::vec3(0.0f, 0.3f, 0.0f)};
                    if (rig.hatch.has_value())
                        hatch.position = glm::vec3(
                            rig.restTransforms[*rig.hatch] *
                            glm::vec4((rig.shape->bounds[*rig.hatch].lowest + rig.shape->bounds[*rig.hatch].highest) * 0.5f,
                                      1.0f));
                    AddBurningHole(hatch, {.height = 2.6f, .radius = 0.34f, .delay = 0.25f}, random, fires);
                    AddBurningHole(leftEngine, {.height = 2.5f, .radius = 0.50f}, random, fires);
                    AddBurningHole(rightEngine, {.height = 2.1f, .radius = 0.44f, .delay = 0.5f}, random, fires);
                    break;
                }
                case WreckKind::TurnedOver:
                {
                    // Out of the bottom, which looks up now.
                    AddBurningHole(FindBottom(rig, pose, engineX * 0.5f, engineZ),
                                   {.height = 3.0f, .radius = 0.56f, .delay = TurnOverTime * 0.8f}, random, fires);
                    AddBurningHole(FindBottom(rig, pose, -engineX * 0.6f, -engineZ * 0.35f),
                                   {.height = 2.0f, .radius = 0.40f, .delay = TurnOverTime}, random, fires);
                    break;
                }
                case WreckKind::BrokenTrack:
                    AddBurningHole(leftEngine, {.height = 2.9f, .radius = 0.56f}, random, fires);
                    AddBurningHole(rightEngine, {.height = 2.3f, .radius = 0.48f, .delay = 0.3f}, random, fires);
                    break;
            }

            return fires;
        }

        // The way of a wreck from 0 to 1. At 1 it moves no more by itself.
        float CalculateWay(const TankWreck& wreck, float age)
        {
            switch (wreck.kind)
            {
                case WreckKind::BrokenTrack:
                {
                    const float left = 1.0f - glm::clamp(age / RollingTime, 0.0f, 1.0f);
                    return 1.0f - left * left;
                }
                case WreckKind::TurnedOver:
                {
                    // The explosion throws the tank: it is fastest in the first moment.
                    const float left = 1.0f - glm::clamp(age / (TurnOverTime + SlideTime), 0.0f, 1.0f);
                    return 1.0f - left * left;
                }
                case WreckKind::LostTurret:
                case WreckKind::BurntOut:
                    break;
            }

            return 1.0f;
        }

        FootprintPart CreateFootprint(const World::Placement& placement, const TankRig& rig)
        {
            return FootprintPart{.middle = glm::vec2(placement.position.x, placement.position.z),
                                 .size = rig.hullSize,
                                 .heading = placement.heading,
                                 .height = rig.hullSize.x * 0.5f};
        }

        // Where the hull is after a share of its way.
        World::Placement CalculatePlacement(const TankWreck& wreck, float way)
        {
            // A tank that rolls on moves along the middle of its bend.
            const float bendShare = wreck.kind == WreckKind::BrokenTrack ? 0.4f : 0.0f;
            const glm::quat bend = glm::angleAxis(wreck.turn * bendShare * way, VerticalAxis);

            return World::Placement{.position = wreck.position + bend * (wreck.way * way),
                                    .heading = wreck.heading + wreck.turn * way * way};
        }

        // The explosion below one side throws the tank up and turns it around its long axis. Everything begins with one push:
        // the turn is fastest at first, and the tank flies like a stone. Then the roof strikes the ground and bounces.
        World::Lean CalculateTurnOver(const TankWreck& wreck, const TankRig& rig, const std::vector<glm::mat4>& pose,
                                      float groundHeight, float age)
        {
            constexpr float FlightHeight = 1.15f; // In meters
            constexpr float BounceHeight = 0.14f;
            constexpr float BounceTime = 0.30f;           // In seconds
            constexpr float Rocking = glm::radians(9.0f); // Around the last position
            constexpr float Pitching = glm::radians(8.0f);
            constexpr float Sinking = 0.06f; // In meters

            const float way = glm::clamp(age / TurnOverTime, 0.0f, 1.0f);
            const float left = 1.0f - way;
            const float turned = 1.0f - std::pow(left, 1.6f);
            World::Lean lean = wreck.lean;
            lean.roll = glm::mix(wreck.lean.roll, wreck.roll, turned);
            lean.pitch = wreck.lean.pitch * left + Pitching * std::sin(way * glm::radians(180.0f));

            float height = FlightHeight * 4.0f * way * left;
            if (const float rest = age - TurnOverTime; rest > 0.0f)
            {
                lean.roll += std::copysign(Rocking, wreck.roll) * std::exp(-4.0f * rest) * std::sin(11.0f * rest);
                const float bounce = std::min(rest / BounceTime, 1.0f);
                height = BounceHeight * 4.0f * bounce * (1.0f - bounce);
            }

            const glm::mat4 rotation =
                glm::rotate(glm::rotate(glm::mat4(1.0f), lean.pitch, RightAxis), lean.roll, BackwardsAxis);
            const float lying = groundHeight - FindLowestHeight(*rig.shape, pose, rotation) - Sinking;

            // At first the tank still stands on its tracks, which are not armor.
            lean.height = glm::mix(wreck.lean.height, lying, glm::smoothstep(0.0f, 0.45f, way)) + height;

            return lean;
        }

        glm::mat4 CalculateTurretTransform(const TankWreck::Flight& flight, float age)
        {
            constexpr float FlightHeight = 2.3f; // In meters
            constexpr float HopHeight = 0.20f;
            constexpr float Wobble = glm::radians(7.0f);

            const float way = glm::clamp(age / FlightTime, 0.0f, 1.0f);
            glm::vec3 position = glm::mix(flight.start, flight.end, way);
            position.y += FlightHeight * 4.0f * way * (1.0f - way);

            const glm::vec3 direction =
                glm::normalize(glm::vec3(flight.end.x - flight.start.x, 0.0f, flight.end.z - flight.start.z));
            const glm::vec3 axis = glm::cross(VerticalAxis, direction);
            glm::quat rotation =
                glm::angleAxis(glm::radians(360.0f) * way, axis) * glm::slerp(flight.startRotation, flight.endRotation, way);
            if (const float hop = (age - FlightTime) / HopTime; hop > 0.0f && hop < 1.0f)
            {
                position.y += HopHeight * 4.0f * hop * (1.0f - hop);
                rotation = glm::angleAxis(Wobble * std::sin(hop * glm::radians(360.0f)) * (1.0f - hop), axis) * rotation;
            }

            return CreateTransform(position, rotation);
        }

        // It lays the grass down and singes it.
        void AddTurretPrint(const TankWreck::Flight& flight, const World::GroundMap& ground,
                            std::vector<Renderer::TrackPrint>& prints)
        {
            constexpr float Radius = 1.25f;
            constexpr float Burn = 0.55f;

            const glm::vec2 place(flight.end.x, flight.end.z);
            if (!ground.IsOnBridge(place) && ground.ReadWaterDepth(place) <= 0.0f)
                prints.push_back(Renderer::TrackPrint{
                    .middle = place, .halfWidth = Radius, .halfLength = Radius, .burn = Burn, .seed = glm::fract(place.x)});
        }

        // The links do not run, so they smear the ground.
        void AddDragPrints(const TankRig& rig, const World::Placement& placement, const glm::vec3& way,
                           const World::GroundMap& ground, std::vector<Renderer::TrackPrint>& prints)
        {
            const glm::vec3 forward = GetForward(placement.heading);
            const glm::vec3 right = GetRight(placement.heading);
            for (const TankRig::Track& track : rig.tracks)
            {
                const glm::vec3 middle =
                    placement.position + right * track.contact.middle.x - forward * track.contact.middle.y;
                const glm::vec2 place(middle.x, middle.z);
                if (!ground.IsOnBridge(place))
                    prints.push_back(Renderer::TrackPrint{.middle = place,
                                                          .forward = glm::vec2(forward.x, forward.z),
                                                          .halfWidth = track.contact.size.x * 0.5f,
                                                          .halfLength = track.contact.size.y * 0.5f,
                                                          .direction = glm::dot(way, forward) < 0.0f ? -1.0f : 1.0f});
            }
        }

        // The earth stays burnt where the wreck was.
        void AddSinkingPrint(const glm::vec3& position, const World::GroundMap& ground,
                             std::vector<Renderer::TrackPrint>& prints)
        {
            constexpr float Radius = 1.9f;
            constexpr float Burn = 0.7f;

            const glm::vec2 place(position.x, position.z);
            if (!ground.IsOnBridge(place) && ground.ReadWaterDepth(place) <= 0.0f)
                prints.push_back(Renderer::TrackPrint{
                    .middle = place, .halfWidth = Radius, .halfLength = Radius, .burn = Burn, .seed = glm::fract(place.x)});
        }

        // Whether a tank wants to drive on, but the thing in front of it does not let it.
        bool IsPushedByTank(const entt::registry& registry, const FootprintPart& shape)
        {
            constexpr float NecessaryLoss = 0.05f; // Of the speed in one tick, in meters per second
            constexpr float Reach = 0.2f;          // In meters

            for (const auto [tank, drive, rig, placement] :
                 registry.view<const TankDrive, const TankRig, const World::Placement>().each())
            {
                if (drive.moveDirection == glm::vec2(0.0f) || drive.lostSpeed < NecessaryLoss)
                    continue;

                const glm::vec3 front =
                    placement.position + GetForward(placement.heading) * (rig.hullSize.y * (drive.isReversing ? -0.5f : 0.5f));
                for (const float side : {-0.5f, 0.0f, 0.5f})
                {
                    const glm::vec3 point = front + GetRight(placement.heading) * (rig.hullSize.x * side);
                    if (CalculateDistance(glm::vec2(point.x, point.z), shape) < Reach)
                        return true;
                }
            }

            return false;
        }

        // Counts for how long tanks push it in vain.
        bool IsJammed(const entt::registry& registry, const World::Placement& placement, const TankRig& rig, float seconds,
                      TankWreck& wreck)
        {
            constexpr float NecessaryWay = 0.4f; // In meters
            constexpr float Patience = 1.8f;     // In seconds: shorter than the one of a tank, see SteerAlongWays()

            if (glm::distance(placement.position, wreck.jamPlace) > NecessaryWay)
            {
                wreck.jamPlace = placement.position;
                wreck.jamTime = 0.0f;
            }
            if (IsPushedByTank(registry, CreateFootprint(placement, rig)))
                wreck.jamTime += seconds;

            return wreck.jamTime > Patience;
        }

        // Tells the others where it lies now, but not for every centimeter: they look for new ways then.
        void UpdateObstacle(DrivingObstacle& obstacle, const World::Placement& placement, const TankRig& rig)
        {
            constexpr float NecessaryWay = 0.4f; // In meters
            constexpr float NecessaryTurn = glm::radians(8.0f);

            const FootprintPart shape = CreateFootprint(placement, rig);
            const FootprintPart& known = obstacle.movedShapes.empty() ? obstacle.shapes.front() : obstacle.movedShapes.front();
            if (glm::distance(shape.middle, known.middle) > NecessaryWay ||
                std::abs(Core::CalculateTurn(known.heading, shape.heading)) > NecessaryTurn)
                obstacle.movedShapes = {shape};
        }

        // Together with everything that has come off.
        void Sink(TankWreck& wreck, World::Stance& stance, LooseParts* loose, float seconds)
        {
            constexpr float SinkingDuration = 2.0f; // In seconds
            constexpr float Depth = 3.0f;           // In meters. The barrel may point up

            wreck.sinkingTime += seconds;
            const float way = std::min(wreck.sinkingTime / SinkingDuration, 1.0f);
            wreck.depth = Depth * way * way;

            const float step = wreck.depth - wreck.previousDepth;
            stance.lean.height -= step;
            if (loose != nullptr)
                for (LoosePart& part : loose->parts)
                    part.motion.position.y -= step;
        }

        bool IsBuried(const TankWreck& wreck)
        {
            return wreck.isSinking && wreck.depth > 0.0f && wreck.depth == wreck.previousDepth;
        }

        glm::mat4 CalculateLinkTransform(const TankWreck::Flight& flight, float age)
        {
            const float way = CalculateFall(age / LinkFallTime);

            return CreateTransform(glm::mix(flight.start, flight.end, way),
                                   glm::slerp(flight.startRotation, flight.endRotation, way));
        }

        // The wreck without what has flown off.
        void PoseHull(const TankWreck& wreck, const TankRig& rig, float age, std::vector<glm::mat4>& nodeTransforms)
        {
            constexpr float BarrelDrop = glm::radians(9.0f);
            constexpr float HatchTurn = glm::radians(112.0f);

            std::array<float, SideCount> distances = wreck.distances;
            if (wreck.kind == WreckKind::BrokenTrack)
                for (float& distance : distances)
                    distance += glm::dot(wreck.way, GetForward(wreck.heading)) * CalculateWay(wreck, age);

            const float collapse = CalculateFall(age / CollapseTime);
            const float calm = 1.0f - collapse;
            PoseTank(rig, distances, wreck.turretTurn + wreck.turretMovement * glm::smoothstep(0.0f, 1.0f, age),
                     HullTilt{.pitch = wreck.tilt.pitch * calm, .roll = wreck.tilt.roll * calm}, 0.0f, nodeTransforms);
            if (wreck.kind == WreckKind::BurntOut || wreck.kind == WreckKind::BrokenTrack)
                nodeTransforms[rig.barrel] = glm::rotate(nodeTransforms[rig.barrel], -BarrelDrop * collapse, RightAxis);
            if (wreck.kind == WreckKind::BurntOut && rig.hatch.has_value())
                nodeTransforms[*rig.hatch] = glm::rotate(nodeTransforms[*rig.hatch], HatchTurn * collapse, RightAxis);
            if (wreck.kind == WreckKind::LostTurret && rig.inside.has_value())
                nodeTransforms[*rig.inside] = rig.restTransforms[*rig.inside];
        }
    }

    std::vector<WreckKind> FindWreckKinds(const entt::registry& registry, entt::entity tank, const glm::vec3& shellDirection,
                                          std::optional<WreckKind> lastKind)
    {
        constexpr float MinSpeed = 1.5f;     // In meters per second
        constexpr float MinSideShare = 0.5f; // Of the shell: about 30 degrees from the long axis of the tank

        std::vector<WreckKind> kinds{WreckKind::BurntOut};
        if (registry.get<TankRig>(tank).inside.has_value())
            kinds.push_back(WreckKind::LostTurret);
        if (std::abs(glm::dot(shellDirection, GetRight(registry.get<World::Placement>(tank).heading))) > MinSideShare)
            kinds.push_back(WreckKind::TurnedOver);
        if (const TankDrive* drive = registry.try_get<TankDrive>(tank); drive != nullptr && std::abs(drive->speed) > MinSpeed)
            kinds.push_back(WreckKind::BrokenTrack);

        if (lastKind.has_value())
            std::erase(kinds, *lastKind);
        if (kinds.empty())
            kinds.push_back(WreckKind::TurnedOver); // Better than the same end once more

        return kinds;
    }

    entt::entity WreckTank(entt::registry& registry, Physics::PhysicsWorld& physics, entt::entity tank, const ShellHit& hit,
                           WreckKind kind, const World::GroundMap& ground, Core::RandomGenerator& random)
    {
        constexpr float FlightLength = 3.5f; // Of the turret, in meters
        constexpr float TurretRoom = 1.0f;
        constexpr float TurnOverLength = 1.2f;
        constexpr float RollingLength = 2.0f;

        const World::Placement placement = registry.get<World::Placement>(tank);
        const TankRig rig = registry.get<TankRig>(tank);
        const std::vector<glm::mat4> pose = registry.get<World::Pose>(tank).nodeTransforms;
        const float speed = registry.get<TankDrive>(tank).speed;
        const Physics::BodyHandle body = registry.get<Physics::BodyHandle>(tank);

        TankWreck wreck{
            .kind = kind,
            .position = placement.position,
            .heading = placement.heading,
            .lean = registry.get<World::Stance>(tank).lean,
            .distances = registry.get<TankTracks>(tank).distances,
            .turretTurn = registry.get<TankTurret>(tank).heading - placement.heading,
            .tilt = registry.get<HullSway>(tank).tilt,
        };
        const float hitSide = FindHitSide(placement.heading, hit.direction);
        switch (kind)
        {
            case WreckKind::LostTurret:
            {
                const glm::mat4 start =
                    World::CalculateTransform(registry, tank, 1.0f) * CalculateNodeTransform(*rig.shape, pose, rig.turret);
                const float length = std::max(
                    FindFreeWay(physics, body, placement.position, hit.direction, FlightLength, TurretRoom, TurretRoom), 1.5f);
                wreck.turret = PlanTurretFlight(rig, start, hit.direction, length, ground, random);
                break;
            }
            case WreckKind::BurntOut:
                wreck.turretMovement = glm::radians(random.Generate(14.0f, 26.0f)) * -hitSide;
                break;
            case WreckKind::TurnedOver:
            {
                const glm::vec3 direction = GetRight(placement.heading) * -hitSide;
                wreck.way = direction * FindFreeWay(physics, body, placement.position, direction, TurnOverLength,
                                                    rig.hullSize.x * 0.5f, rig.hullSize.y * 0.45f);
                wreck.roll = glm::radians(random.Generate(148.0f, 156.0f)) * hitSide;
                wreck.turn = glm::radians(random.Generate(-16.0f, 16.0f));
                break;
            }
            case WreckKind::BrokenTrack:
            {
                // The side without a track brakes, so the tank turns to it.
                wreck.brokenSide = hitSide > 0.0f ? RightSide : LeftSide;
                const float way = speed < 0.0f ? -1.0f : 1.0f;
                const glm::vec3 direction = GetForward(placement.heading) * way;
                wreck.way = direction * FindFreeWay(physics, body, placement.position, direction, RollingLength,
                                                    rig.hullSize.y * 0.5f, rig.hullSize.x * 0.45f);
                wreck.turn =
                    glm::radians(random.Generate(24.0f, 36.0f)) * -hitSide * way * (glm::length(wreck.way) / RollingLength);
                PlanLinks(registry, tank, ground, random, wreck);
                break;
            }
        }

        const entt::entity remains = registry.create();
        registry.emplace<World::Placement>(remains, placement);
        registry.emplace<World::PreviousPlacement>(
            remains, World::PreviousPlacement{.position = placement.position, .heading = placement.heading});
        registry.emplace<World::Stance>(remains, World::Stance{.lean = wreck.lean, .previousLean = wreck.lean});
        registry.emplace<World::Appearance>(remains, World::Appearance(registry.get<World::Appearance>(tank)));
        registry.emplace<World::Pose>(remains, World::Pose{.nodeTransforms = pose});
        registry.emplace<TankRig>(remains, rig);
        registry.emplace<TankDamage>(remains, TankDamage(registry.get<TankDamage>(tank)));
        WreckFires fires = CreateFires(rig, pose, kind, random);
        registry.emplace<Burning>(remains, std::move(fires.burning));
        if (const World::HitMarks* marks = registry.try_get<World::HitMarks>(tank); marks != nullptr)
            fires.holes.insert(fires.holes.begin(), marks->marks.begin(), marks->marks.end());
        registry.emplace<World::HitMarks>(remains, World::HitMarks{.marks = std::move(fires.holes)});
        if (const LooseParts* parts = registry.try_get<LooseParts>(tank); parts != nullptr)
            registry.emplace<LooseParts>(remains, LooseParts(*parts));

        // The body goes over to the wreck. The others find their way around the place where it will come to rest.
        physics.SetPlace(body, placement.position, placement.heading);
        registry.emplace<Physics::BodyHandle>(remains, body);
        registry.emplace<Solid>(remains, Solid{.material = Material::Metal, .bodies = {body}});
        registry.emplace<DrivingObstacle>(
            remains,
            DrivingObstacle{.hindrance = Hindrance::Wreck, .shapes = {CreateFootprint(CalculatePlacement(wreck, 1.0f), rig)}});
        registry.emplace<TankWreck>(remains, std::move(wreck));
        if (rig.canister.has_value())
            TearOff(registry, remains, *rig.canister,
                    GetRight(placement.heading) * random.Generate(-3.0f, -1.5f) +
                        glm::vec3(random.Generate(-1.0f, 1.0f), random.Generate(5.0f, 7.0f), random.Generate(-1.0f, 1.0f)),
                    glm::vec3(random.Generate(-8.0f, 8.0f), random.Generate(-5.0f, 5.0f), random.Generate(-8.0f, 8.0f)));

        registry.destroy(tank);

        return remains;
    }

    void MoveWrecks(entt::registry& registry, Physics::PhysicsWorld& physics, const World::GroundMap& ground, float seconds,
                    std::vector<Renderer::TrackPrint>& prints)
    {
        constexpr float MaxBurn = 0.68f; // Some of the paint always stays
        constexpr float FirstBurn = 0.25f;
        constexpr float Collapse = glm::radians(2.6f); // To the side without a track

        std::vector<entt::entity> buried;
        for (const auto [entity, wreck, placement, stance, appearance, rig, pose, obstacle] :
             registry
                 .view<TankWreck, World::Placement, World::Stance, World::Appearance, const TankRig, const World::Pose,
                       DrivingObstacle>()
                 .each())
        {
            const bool wasMovingItself = CalculateWay(wreck, wreck.age) < 1.0f;
            wreck.previousAge = wreck.age;
            wreck.age += seconds;
            wreck.previousDepth = wreck.depth;
            stance.previousLean = stance.lean;
            appearance.burn = glm::mix(FirstBurn, MaxBurn, glm::smoothstep(0.0f, BurnTime, wreck.age));
            if (wreck.turret.has_value() && wreck.previousAge < FlightTime && wreck.age >= FlightTime)
                AddTurretPrint(*wreck.turret, ground, prints);

            if (wreck.isSinking)
            {
                constexpr float LowDepth = 1.3f; // In meters. Tanks drive over what is still to be seen

                Sink(wreck, stance, registry.try_get<LooseParts>(entity), seconds);
                if (const Physics::BodyHandle* body = registry.try_get<Physics::BodyHandle>(entity);
                    body != nullptr && wreck.depth > LowDepth)
                {
                    physics.Remove(*body);
                    registry.remove<Physics::BodyHandle, Solid>(entity);
                }
                if (IsBuried(wreck) && !obstacle.isOnMap)
                    buried.push_back(entity);
                continue;
            }

            const Physics::BodyHandle body = registry.get<Physics::BodyHandle>(entity);
            bool isPushed = false;
            if (wasMovingItself)
            {
                placement = CalculatePlacement(wreck, CalculateWay(wreck, wreck.age));
                physics.SetPlace(body, placement.position, placement.heading);
            }
            else
            {
                constexpr float SmallestWay = 0.0005f; // In meters
                constexpr float SmallestTurn = 0.0005f;

                const Physics::BodyState state = physics.GetState(body);
                const glm::vec3 place(state.position.x, placement.position.y, state.position.z);
                const glm::vec3 pushedWay = place - placement.position;
                isPushed = glm::length(pushedWay) > SmallestWay ||
                           std::abs(Core::CalculateTurn(placement.heading, state.heading)) > SmallestTurn;
                if (isPushed)
                {
                    placement.position = place;
                    placement.heading = state.heading;
                    AddDragPrints(rig, placement, pushedWay, ground, prints);
                    UpdateObstacle(obstacle, placement, rig);
                }
                physics.LetBePushed(body);
                if (IsJammed(registry, placement, rig, seconds, wreck))
                {
                    AddSinkingPrint(placement.position, ground, prints);
                    wreck.isSinking = true;
                    obstacle.isGone = true;
                    physics.SetPlace(body, placement.position, placement.heading);
                    continue;
                }
            }

            switch (wreck.kind)
            {
                case WreckKind::TurnedOver:
                    if (isPushed || wreck.age < TurnOverTime + RockingTime)
                        stance.lean = CalculateTurnOver(wreck, rig, pose.nodeTransforms,
                                                        ReadGround(ground, placement.position), wreck.age);
                    break;
                case WreckKind::BrokenTrack:
                {
                    const float side = wreck.brokenSide == LeftSide ? 1.0f : -1.0f;
                    stance.lean = CalculateTankLean(rig, placement, ground);
                    stance.lean.roll += Collapse * side * CalculateFall(wreck.age / LinkSpreadTime);
                    break;
                }
                case WreckKind::LostTurret:
                case WreckKind::BurntOut:
                    if (isPushed)
                        stance.lean = CalculateTankLean(rig, placement, ground);
                    break;
            }
        }
        registry.destroy(buried.begin(), buried.end());
    }

    void RemoveWrecks(entt::registry& registry, Physics::PhysicsWorld& physics, DrivingMap& map)
    {
        std::vector<entt::entity> wrecks;
        for (const auto [entity, wreck, obstacle] : registry.view<const TankWreck, DrivingObstacle>().each())
        {
            wrecks.push_back(entity);
            TakeOffMap(obstacle, map);
            if (const Physics::BodyHandle* body = registry.try_get<Physics::BodyHandle>(entity); body != nullptr)
                physics.Remove(*body);
        }
        registry.destroy(wrecks.begin(), wrecks.end());
    }

    void PoseWrecks(entt::registry& registry, float interpolationFactor)
    {
        for (const auto [entity, wreck, rig, pose] : registry.view<const TankWreck, const TankRig, World::Pose>().each())
        {
            const float age = glm::mix(wreck.previousAge, wreck.age, interpolationFactor);
            PoseHull(wreck, rig, age, pose.nodeTransforms);

            // These lie in the world, wherever the hull goes, but sink together with it. They are roots of the model.
            const float depth = glm::mix(wreck.previousDepth, wreck.depth, interpolationFactor);
            const glm::mat4 toModel = glm::inverse(World::CalculateTransform(registry, entity, interpolationFactor)) *
                                      glm::translate(glm::mat4(1.0f), glm::vec3(0.0f, -depth, 0.0f));
            if (wreck.turret.has_value())
                pose.nodeTransforms[rig.turret] = toModel * CalculateTurretTransform(*wreck.turret, age);
            for (std::size_t number = 0; number < wreck.links.size(); ++number)
            {
                const float start = LinkSpreadTime * static_cast<float>(number) / static_cast<float>(wreck.links.size());
                pose.nodeTransforms[wreck.linkNodes[number]] =
                    toModel * CalculateLinkTransform(wreck.links[number], age - start);
            }
        }
    }
}
