#include "Gameplay/EnemyChase.h"

#include "Core/Math/Angle.h"
#include "Gameplay/Enemy.h"
#include "Gameplay/EnemyGunnery.h"
#include "Gameplay/EnemyOrders.h"
#include "Gameplay/EnemyPost.h"
#include "Gameplay/EnemySenses.h"
#include "Gameplay/TankDriving.h"
#include "Gameplay/WayDriving.h"
#include "Gameplay/WaySearch.h"
#include "World/Components.h"

#include <glm/common.hpp>
#include <glm/geometric.hpp>
#include <glm/trigonometric.hpp>
#include <glm/vec3.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <optional>

namespace SmallCaliber::Gameplay
{
    namespace
    {
        // From the player, in meters. Who drives comes a little nearer than necessary, or it would start and stop all the
        // time.
        constexpr float WantedDistance = 10.0f;
        constexpr float LongestDistance = 13.0f;
        constexpr float ShortestDistance = 6.0f;

        constexpr float SameGoalDistance = 2.0f;

        glm::vec3 GetPoint(glm::vec2 place)
        {
            return glm::vec3(place.x, 0.0f, place.y);
        }

        bool IsOpen(const DrivingMap& map, glm::vec2 place)
        {
            const glm::ivec2 cell = map.FindCell(place);

            return map.IsOnMap(cell) && !map.IsClosed(cell);
        }

        // The radius is how far from its post the enemy may go.
        bool IsAllowed(const EnemyPost& post, float radius, glm::vec2 place)
        {
            return glm::distance(FindNearestPoint(post.line, place), place) <= radius;
        }

        // The place itself, or the nearest one to which the enemy may go.
        glm::vec2 StayNearPost(const EnemyPost& post, float radius, glm::vec2 place)
        {
            if (IsAllowed(post, radius, place))
                return place;

            const glm::vec2 home = FindNearestPoint(post.line, place);

            return home + glm::normalize(place - home) * radius;
        }

        // Straight ahead if the player can be seen from there. Otherwise the way around whatever is between them leads to the
        // player, and the tank stops as soon as it sees it.
        glm::vec2 ChooseGoal(const Physics::PhysicsWorld& physics, const DrivingMap& map, glm::vec2 place, glm::vec2 target)
        {
            constexpr float GoalDistance = 8.0f; // Nearer than it will stop

            const float distance = glm::distance(place, target);
            if (distance <= GoalDistance)
                return target;

            const glm::vec2 goal = target + (place - target) / distance * GoalDistance;

            return IsOpen(map, goal) && physics.IsSightFree(GetPoint(goal), GetPoint(target)) ? goal : target;
        }

        // Somewhere on a circle around the player, as near as possible.
        std::optional<glm::vec2> FindFreePlace(const entt::registry& registry, const Physics::PhysicsWorld& physics,
                                               const DrivingMap& map, entt::entity tank, const EnemyPost& post,
                                               float pursuitRadius, glm::vec2 place, glm::vec2 target)
        {
            constexpr std::array Angles{20.0f, 35.0f, 50.0f, 70.0f, 90.0f};
            constexpr float NecessaryRoom = 5.0f; // To the middle of another tank

            const float radius = std::clamp(glm::distance(place, target), ShortestDistance + 1.0f, WantedDistance);
            const glm::vec2 outwards = glm::normalize(place - target);
            for (const float angle : Angles)
                for (const float side : {1.0f, -1.0f})
                {
                    const float turn = glm::radians(angle) * side;
                    const glm::vec2 direction(outwards.x * std::cos(turn) - outwards.y * std::sin(turn),
                                              outwards.x * std::sin(turn) + outwards.y * std::cos(turn));
                    const glm::vec2 goal = target + direction * radius;
                    const bool isTaken =
                        std::ranges::any_of(registry.view<const Enemy, const World::Placement>().each(),
                                            [&](const auto& entry)
                                            {
                                                const auto& [other, enemy, placement] = entry;
                                                const glm::vec2 otherPlace(placement.position.x, placement.position.z);

                                                return other != tank && glm::distance(otherPlace, goal) < NecessaryRoom;
                                            });
                    if (!isTaken && IsOpen(map, goal) && IsAllowed(post, pursuitRadius, goal) &&
                        IsFireLineFree(registry, physics, tank, goal, target))
                        return goal;
                }

            return std::nullopt;
        }

        void Stop(entt::registry& registry, entt::entity tank)
        {
            registry.remove<WayDriving>(tank);
            registry.get<TankDrive>(tank).moveDirection = glm::vec2(0.0f);
        }

        // The player moves all the time, but a new search in every tick would be much too expensive.
        void DriveTo(entt::registry& registry, entt::entity tank, Chasing& chasing, glm::vec2 goal)
        {
            constexpr float ShortPause = 1.0f; // In seconds
            constexpr float LongPause = 3.0f;  // If the tank was not able to get there

            WayDriving* const driving = registry.try_get<WayDriving>(tank);
            const bool isSameGoal = glm::distance(goal, chasing.goal) < SameGoalDistance;
            if (driving != nullptr && isSameGoal)
                return;
            if (chasing.timeSinceOrder < (isSameGoal ? LongPause : ShortPause))
                return;

            chasing.goal = goal;
            chasing.timeSinceOrder = 0.0f;
            if (driving != nullptr)
            {
                driving->goal = goal;
                driving->isSearchNeeded = true;
            }
            else
            {
                registry.emplace<WayDriving>(tank, WayDriving{.goal = goal});
            }
        }

        // Straight back with the front to the player, if there is nothing behind the tank.
        void BackOff(entt::registry& registry, const DrivingMap& map, entt::entity tank, const EnemyPost& post,
                     float pursuitRadius, glm::vec2 place, float heading, glm::vec2 target)
        {
            constexpr float LookBack = 4.0f;      // In meters
            constexpr float HighestCost = 1.2f;   // For a meter: not through a brook or a fence
            constexpr float NecessaryRoom = 5.0f; // To the middle of another tank
            constexpr float LargestTurn = glm::radians(60.0f);

            Stop(registry, tank);

            const glm::vec2 away = glm::normalize(place - target);
            const glm::vec2 front(-std::sin(heading), -std::cos(heading)); // Up on the screen is -Z
            const glm::vec2 behind = place + away * LookBack;
            const bool isTaken =
                std::ranges::any_of(registry.view<const TankDrive, const World::Placement>().each(),
                                    [&](const auto& entry)
                                    {
                                        const auto& [other, drive, placement] = entry;
                                        const glm::vec2 otherPlace(placement.position.x, placement.position.z);

                                        return other != tank && glm::distance(otherPlace, behind) < NecessaryRoom;
                                    });
            if (!isTaken && glm::dot(front, -away) > std::cos(LargestTurn) && IsAllowed(post, pursuitRadius, behind) &&
                CalculateLineCost(map, place, behind) <= LookBack * HighestCost)
                registry.get<TankDrive>(tank).moveDirection = glm::vec2(away.x, -away.y);
        }

        void GoBack(entt::registry& registry, entt::entity tank, const EnemyPost& post)
        {
            registry.remove<Chasing>(tank);
            Stop(registry, tank);
            if (registry.all_of<RouteDriving>(tank))
                ResumeRoute(registry, tank);
            else
                registry.emplace<WayDriving>(tank, WayDriving{.goal = post.line.front()});
            if (post.heading.has_value())
                registry.emplace_or_replace<TurningBack>(tank, TurningBack{.heading = *post.heading});
        }

        // On the spot, after the tank has arrived.
        void TurnBack(entt::registry& registry, entt::entity tank, float heading)
        {
            constexpr float Tolerance = glm::radians(1.0f);
            constexpr float LargestTurn = glm::radians(89.0f); // To the back it would drive backwards
            constexpr float Creeping = 0.01f;                  // The hull turns at full speed, but hardly drives

            TankDrive& drive = registry.get<TankDrive>(tank);
            const float turn = Core::CalculateTurn(heading, registry.get<TurningBack>(tank).heading);
            if (std::abs(turn) < Tolerance)
            {
                drive.moveDirection = glm::vec2(0.0f);
                registry.remove<TurningBack>(tank);
                return;
            }

            const float wantedHeading = heading + std::clamp(turn, -LargestTurn, LargestTurn);
            drive.moveDirection = glm::vec2(-std::sin(wantedHeading), std::cos(wantedHeading)) * Creeping;
        }

        // Nobody is seen. Returns whether the tank is at the place where the player or a noise was, or as near as it can get.
        bool DriveToLastPlace(entt::registry& registry, entt::entity tank, Chasing& chasing, glm::vec2 place, glm::vec2 goal)
        {
            const bool isDriving = registry.all_of<WayDriving>(tank);
            const bool wasThere = !isDriving && glm::distance(goal, chasing.goal) < SameGoalDistance;
            if (wasThere || glm::distance(place, goal) < SameGoalDistance)
                return true;

            DriveTo(registry, tank, chasing, goal);

            return false;
        }

        // Who stands has nothing else to do. A patrol would come there sooner or later.
        bool LooksAfterNoises(const entt::registry& registry, entt::entity tank)
        {
            const RouteDriving* const route = registry.try_get<const RouteDriving>(tank);

            return route == nullptr || route->isFinished;
        }
    }

    void ChasePlayers(entt::registry& registry, const Physics::PhysicsWorld& physics, const DrivingMap& map, float seconds)
    {
        for (const auto [tank, senses, post, placement, drive] :
             registry.view<EnemySenses, const EnemyPost, const World::Placement, TankDrive>().each())
        {
            if (post.isHolding)
                continue;

            const bool hasReason =
                senses.suspiciousPlace.has_value() &&
                (senses.isPlayerKnown || registry.all_of<Chasing>(tank) || LooksAfterNoises(registry, tank));
            if (!hasReason)
            {
                if (registry.all_of<Chasing>(tank))
                    GoBack(registry, tank, post);
                else if (registry.all_of<TurningBack>(tank) && !registry.all_of<WayDriving>(tank))
                    TurnBack(registry, tank, placement.heading);
                continue;
            }
            if (!registry.all_of<Chasing>(tank))
            {
                constexpr float LongAgo = 10.0f; // So the first order comes at once

                Stop(registry, tank);
                registry.remove<TurningBack>(tank);
                registry.emplace<Chasing>(tank, Chasing{.timeSinceOrder = LongAgo});
            }

            Chasing& chasing = registry.get<Chasing>(tank);
            chasing.timeSinceOrder += seconds;

            // A friend in the way may drive on, but who is going aside brings it to an end.
            constexpr float LongestWayAside = 4.0f; // In seconds
            const bool isDriving = registry.all_of<WayDriving>(tank);
            chasing.isGoingAside &= isDriving && senses.isPlayerNoticed && chasing.timeSinceOrder < LongestWayAside;
            if (chasing.isGoingAside)
                continue;

            const glm::vec2 place(placement.position.x, placement.position.z);
            const glm::vec2 target(senses.suspiciousPlace->x, senses.suspiciousPlace->z);
            const float pursuitRadius =
                post.isPursuitEndless ? std::numeric_limits<float>::max() : senses.ranges.pursuitRadius;
            if (!senses.isPlayerNoticed)
            {
                constexpr float SearchTime = 5.0f;  // In seconds
                constexpr float LongestWay = 20.0f; // In seconds. Then it gives up, for example behind a tank that stands

                chasing.isBackingOff = false;
                if (chasing.lastPlace != *senses.suspiciousPlace)
                {
                    chasing.lastPlace = *senses.suspiciousPlace;
                    chasing.timeWithoutNews = 0.0f;
                }
                chasing.timeWithoutNews += seconds;

                const float radius = senses.isPlayerKnown ? pursuitRadius : senses.ranges.postRadius;
                if (senses.isSearching || chasing.timeWithoutNews > LongestWay)
                {
                    Stop(registry, tank);
                    continue;
                }

                // The crew does not forget what it is driving for.
                senses.attentionLeft = SearchTime;
                senses.isSearching = DriveToLastPlace(registry, tank, chasing, place, StayNearPost(post, radius, target));
                continue;
            }

            const float distance = glm::distance(place, target);
            const bool isInReach = distance <= (isDriving ? WantedDistance : LongestDistance) &&
                                   physics.IsSightFree(placement.position, *senses.suspiciousPlace);
            if (!isInReach)
            {
                chasing.isBackingOff = false;
                const glm::vec2 goal = StayNearPost(post, pursuitRadius, ChooseGoal(physics, map, place, target));
                if (glm::distance(place, goal) < SameGoalDistance)
                    Stop(registry, tank);
                else
                    DriveTo(registry, tank, chasing, goal);
                continue;
            }

            constexpr float ComfortableDistance = 8.0f; // Here who backs off stops again
            chasing.isBackingOff = distance < (chasing.isBackingOff ? ComfortableDistance : ShortestDistance);
            if (!IsFireLineFree(registry, physics, tank, place, target))
            {
                const std::optional<glm::vec2> freePlace =
                    FindFreePlace(registry, physics, map, tank, post, pursuitRadius, place, target);
                Stop(registry, tank);
                if (freePlace.has_value())
                {
                    DriveTo(registry, tank, chasing, *freePlace);
                    chasing.isGoingAside = registry.all_of<WayDriving>(tank);
                }
            }
            else if (chasing.isBackingOff)
            {
                BackOff(registry, map, tank, post, pursuitRadius, place, placement.heading, target);
            }
            else
            {
                Stop(registry, tank);
            }
        }
    }
}
