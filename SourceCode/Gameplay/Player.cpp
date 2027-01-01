#include "Gameplay/Player.h"

#include "Gameplay/AimAssist.h"
#include "Gameplay/Breakables.h"
#include "Gameplay/Cover.h"
#include "Gameplay/Solid.h"
#include "Gameplay/TankGun.h"
#include "Gameplay/TankRig.h"
#include "Gameplay/TankTurret.h"
#include "World/Components.h"
#include "World/SceneObjects.h"

#include <glm/common.hpp>
#include <glm/geometric.hpp>
#include <glm/mat4x4.hpp>
#include <glm/vec4.hpp>

#include <algorithm>
#include <cmath>
#include <limits>
#include <optional>

namespace SmallCaliber::Gameplay
{
    namespace
    {
        constexpr float ShortestAim = 4.0f; // In meters: nearer than this, a tank would fire at its own tracks

        // The heading is 0 when the barrel points to -Z and grows counter-clockwise.
        glm::vec3 FindBarrelDirection(const TankTurret& turret, float interpolationFactor = 1.0f)
        {
            const float heading = InterpolateHeading(turret, interpolationFactor);

            return glm::vec3(-std::sin(heading), 0.0f, -std::cos(heading));
        }

        // How far one can go from a point in this direction and is still in the picture.
        float FindWayToEdge(const glm::vec3& from, const glm::vec3& direction, const Renderer::Camera& camera,
                            float aspectRatio)
        {
            constexpr float VisibleShare = 0.92f; // Of the picture, so that the whole aim is seen

            const glm::mat4 matrix = Renderer::CalculateViewProjection(camera, aspectRatio);
            const glm::vec4 start = matrix * glm::vec4(from, 1.0f);
            const glm::vec4 step = matrix * glm::vec4(direction, 0.0f);

            // Along a straight way, the distance to every edge of the picture changes evenly.
            float way = std::numeric_limits<float>::max();
            for (const int axis : {0, 1})
            {
                for (const float side : {-1.0f, 1.0f})
                {
                    const float room = start.w * VisibleShare - side * start[axis];
                    const float change = step.w * VisibleShare - side * step[axis];
                    if (change < 0.0f)
                        way = std::min(way, std::max(room, 0.0f) / -change);
                }
            }

            return way;
        }

        // The place under the mouse. If the mouse is on something that stops shells, it is the place at the height of the
        // barrel, otherwise the one on the ground.
        glm::vec3 FindPlaceUnderMouse(const Physics::PhysicsWorld& physics, const Renderer::Camera& camera, float aspectRatio,
                                      const glm::vec2& aimPlace, float barrelHeight, Physics::BodyHandle ownBody)
        {
            const glm::vec3 high = Renderer::FindPointAtHeight(camera, aspectRatio, aimPlace, barrelHeight);
            const glm::vec3 low = Renderer::FindPointAtHeight(camera, aspectRatio, aimPlace, 0.0f);

            // A look that begins inside of a thing does not find it, so it goes both ways.
            const bool isOnThing = physics.FindHit(high, low, ownBody) || physics.FindHit(low, high, ownBody);

            return isOnThing ? high : low;
        }

        // The nearest thing in front of the tank that its shells would pass as its cover, although only shells clear the way
        // there. Fences do not count: a tank drives through them.
        std::optional<float> FindWayToBarrier(const entt::registry& registry, const Physics::PhysicsWorld& physics,
                                              const glm::vec3& axis, const glm::vec3& direction)
        {
            std::optional<float> nearest;
            for (const Physics::Hit& hit : physics.FindCover(axis, axis + direction * LongestWayToCover))
            {
                const entt::entity entity = FindSolid(registry, hit.body);
                const Breakable* const thing = entity != entt::null ? registry.try_get<const Breakable>(entity) : nullptr;
                const float way = glm::dot(hit.position - axis, direction);
                if (thing != nullptr && thing->breakage.hitsToBreak > 0 && way < nearest.value_or(LongestWayToCover))
                    nearest = way;
            }

            return nearest;
        }

        // Where the turret has to turn for the stick.
        glm::vec3 FindStickDirection(const entt::registry& registry, const Physics::PhysicsWorld& physics, entt::entity tank,
                                     const Renderer::Camera& camera, float aspectRatio)
        {
            const Player& player = registry.get<Player>(tank);
            const glm::vec3 direction(player.aimDirection.x, 0.0f, -player.aimDirection.y); // Up on the screen is -Z
            if (!player.isAimAssisted)
                return direction;

            glm::vec3 position = registry.get<World::Placement>(tank).position;
            position.y = 0.0f;
            const float longestWay = std::min(registry.get<TankDrive>(tank).handling.shellRange,
                                              FindWayToEdge(position, direction, camera, aspectRatio));

            return AssistAim(registry, physics, tank, direction, longestWay);
        }

        bool IsTank(const entt::registry& registry, Physics::BodyHandle body)
        {
            const auto tanks = registry.view<const TankDrive, const Physics::BodyHandle>();

            return std::ranges::any_of(tanks, [&](entt::entity tank)
                                       { return tanks.get<const Physics::BodyHandle>(tank).value == body.value; });
        }
    }

    void ApplyControls(entt::registry& registry, int playerNumber, const Input::TankControls& controls)
    {
        for (const auto [entity, player, drive, gun, turret] :
             registry.view<Player, TankDrive, TankGun, const TankTurret>().each())
        {
            if (player.number != playerNumber)
                continue;

            drive.moveDirection = controls.moveDirection;
            drive.orderedHeading.reset();
            if (controls.isTurningRound && glm::length(controls.moveDirection) > 0.0f)
                drive.orderedHeading = std::atan2(-controls.moveDirection.x, controls.moveDirection.y);
            gun.isFiring = controls.isFiring;
            player.stickTilt = std::min(glm::length(controls.aimDirection), 1.0f);

            if (glm::length(controls.aimDirection) > 0.0f)
            {
                player.aimDirection = glm::normalize(controls.aimDirection);
            }
            else if (player.aimPlace.has_value())
            {
                const glm::vec3 direction = FindBarrelDirection(turret);
                player.aimDirection = glm::vec2(direction.x, -direction.z);
            }
            player.aimPlace = controls.aimPlace;
        }
    }

    glm::vec2 FindLook(const entt::registry& registry)
    {
        // Of the way from the middle to the edge of the picture. In between, the camera moves softly.
        constexpr float CalmShare = 0.35f;
        constexpr float FullShare = 0.95f;

        const auto players = registry.view<const Player>();
        if (players.size() != 1)
            return glm::vec2(0.0f);

        const Player& player = registry.get<Player>(players.front());
        if (!player.aimPlace.has_value())
            return player.aimDirection * player.stickTilt;

        return glm::sign(*player.aimPlace) * glm::smoothstep(CalmShare, FullShare, glm::abs(*player.aimPlace));
    }

    PlayerAim FindAim(const entt::registry& registry, const Physics::PhysicsWorld& physics, entt::entity tank,
                      const Renderer::Camera& camera, float aspectRatio, float interpolationFactor)
    {
        const Player& player = registry.get<Player>(tank);
        const float barrelHeight = registry.get<TankRig>(tank).muzzleHeight;
        const float range = registry.get<TankDrive>(tank).handling.shellRange;
        const Physics::BodyHandle* const ownBody = registry.try_get<Physics::BodyHandle>(tank);
        const Physics::BodyHandle ignoredBody = ownBody != nullptr ? *ownBody : Physics::BodyHandle{};

        // On the ground, below the axis of the turret.
        glm::vec3 position = World::InterpolatePlacement(registry, tank, interpolationFactor).position;
        position.y = 0.0f;

        const glm::vec3 axis = position + glm::vec3(0.0f, barrelHeight, 0.0f);
        glm::vec3 direction = FindBarrelDirection(registry.get<TankTurret>(tank), interpolationFactor);
        float distance = 0.0f;
        float height = 0.0f;
        if (player.aimPlace.has_value())
        {
            const glm::vec3 place =
                FindPlaceUnderMouse(physics, camera, aspectRatio, *player.aimPlace, barrelHeight, ignoredBody);
            const glm::vec3 way(place.x - position.x, 0.0f, place.z - position.z);
            const float wayLength = glm::length(way);
            distance = std::clamp(wayLength, ShortestAim, range);

            // Right on the tank there is no direction.
            constexpr float ShortestWay = 0.01f;
            direction = wayLength > ShortestWay ? way / wayLength : direction;
            if (distance == wayLength)
                height = place.y;
        }
        else
        {
            // To set the distance with the tilt of a stick is tiresome, so it is always the longest one.
            distance = std::max(std::min(range, FindWayToEdge(position, direction, camera, aspectRatio)), ShortestAim);

            const std::optional<float> wayToBarrier = FindWayToBarrier(registry, physics, axis, direction);
            if (wayToBarrier.has_value() && !IsEnemyAhead(registry, physics, tank, direction, range))
            {
                constexpr float Depth = 0.2f; // In meters, so that the shell meets it
                distance = *wayToBarrier + Depth;
                height = barrelHeight;
            }
        }
        PlayerAim aim{.point = position + direction * distance + glm::vec3(0.0f, height, 0.0f), .shellWay = distance};

        // It would be annoying if a shell fell to the ground one step before a tank.
        constexpr float Reach = 1.5f;       // In meters
        constexpr float WayOfTarget = 3.0f; // Longer than the way a tank gets away while the shell flies
        const glm::vec3 end = axis + direction * std::min(distance + Reach, range);
        const std::optional<Physics::Hit> hit =
            physics.FindHit(axis, end, FindPassedBodies(physics, ignoredBody, axis, direction, distance));
        if (hit.has_value() && IsTank(registry, hit->body))
        {
            const float hitDistance = glm::dot(hit->position - axis, direction);
            if (distance < hitDistance)
                aim.point = axis + direction * hitDistance;
            aim.shellWay = std::max(distance, hitDistance + WayOfTarget);
        }

        return aim;
    }

    void AimTurrets(entt::registry& registry, const Physics::PhysicsWorld& physics, const Renderer::Camera& camera,
                    float aspectRatio)
    {
        for (const auto [tank, player, turret, gun] : registry.view<const Player, TankTurret, TankGun>().each())
        {
            const PlayerAim aim = FindAim(registry, physics, tank, camera, aspectRatio, 1.0f);
            turret.aimPoint = aim.point;
            turret.softness.reset();
            gun.shellWay = aim.shellWay;
            if (!player.aimPlace.has_value())
            {
                constexpr float AimDistance = 10.0f; // In meters. Only the direction matters
                constexpr float Softness = 9.0f;     // Full speed from 40 degrees on

                turret.aimPoint = registry.get<World::Placement>(tank).position +
                                  FindStickDirection(registry, physics, tank, camera, aspectRatio) * AimDistance;
                turret.softness = Softness;
            }
        }
    }

    void SetAimAssist(entt::registry& registry, bool isOn)
    {
        for (const auto [entity, player] : registry.view<Player>().each())
            player.isAimAssisted = isOn;
    }

    void SetPlayerHandling(entt::registry& registry, const TankHandling& handling)
    {
        for (const auto [entity, player, drive] : registry.view<const Player, TankDrive>().each())
            drive.handling = handling;
    }

    glm::vec3 FindMiddleOfPlayers(const entt::registry& registry)
    {
        glm::vec3 sum(0.0f);
        int count = 0;
        for (const auto [entity, player, placement] : registry.view<const Player, const World::Placement>().each())
        {
            sum += placement.position;
            ++count;
        }

        return count > 0 ? sum / static_cast<float>(count) : sum;
    }
}
