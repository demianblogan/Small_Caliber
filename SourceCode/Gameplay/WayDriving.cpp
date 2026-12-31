#include "Gameplay/WayDriving.h"

#include "Core/Math/Angle.h"
#include "Gameplay/GroundShapes.h"
#include "Gameplay/TankDriving.h"
#include "Gameplay/TankTraffic.h"
#include "World/Components.h"

#include <glm/common.hpp>
#include <glm/geometric.hpp>
#include <glm/trigonometric.hpp>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <optional>
#include <span>
#include <utility>
#include <vector>

namespace SmallCaliber::Gameplay
{
    namespace
    {
        constexpr float StepLength = 0.25f; // In meters, for looking along a way
        constexpr float ArrivalDistance = 0.3f;

        // How far the tank has come. Looks only a little ahead: the way may come near to this place once more later.
        float FindPassedLength(const WayDriving& driving, glm::vec2 place)
        {
            constexpr float SearchLength = 3.0f;

            float nearest = driving.passedLength;
            float shortest = glm::distance(place, FindPoint(driving.way, nearest));
            for (float ahead = StepLength; ahead <= SearchLength; ahead += StepLength)
            {
                const float distance = glm::distance(place, FindPoint(driving.way, driving.passedLength + ahead));
                if (distance < shortest)
                {
                    shortest = distance;
                    nearest = driving.passedLength + ahead;
                }
            }

            return std::min(nearest, CalculateLength(driving.way));
        }

        // Whether a tank can drive straight between two places without touching one that stands there.
        bool IsLineFree(std::span<const FootprintPart> standingTanks, glm::vec2 from, glm::vec2 to)
        {
            constexpr float NecessaryRoom = 1.2f; // A little less than on the map

            for (const FootprintPart& tank : standingTanks)
                for (float along = StepLength; along < glm::distance(from, to); along += StepLength)
                    if (CalculateDistance(glm::mix(from, to, along / glm::distance(from, to)), tank) < NecessaryRoom)
                        return false;

            return true;
        }

        // The farthest point ahead to which the tank can drive straight without leaving the good ground of its way.
        glm::vec2 ChooseTarget(const WayDriving& driving, const DrivingMap& map, std::span<const FootprintPart> standingTanks,
                               glm::vec2 place)
        {
            constexpr float Farthest = 3.5f;
            constexpr float Nearest = 1.0f;   // Taken in any case, for example by a tank that was pushed to a wall
            constexpr float Tolerance = 0.3f; // A few squares beside something closed do no harm

            glm::vec2 target = FindPoint(driving.way, driving.passedLength + Nearest);
            glm::vec2 before = FindPoint(driving.way, driving.passedLength);
            float wayCost = 0.0f;
            for (float ahead = StepLength; ahead <= Farthest; ahead += StepLength)
            {
                const glm::vec2 point = FindPoint(driving.way, driving.passedLength + ahead);
                wayCost += CalculateLineCost(map, before, point);
                before = point;
                if (ahead > Nearest &&
                    CalculateLineCost(map, place, point) <=
                        wayCost + glm::distance(place, FindPoint(driving.way, driving.passedLength)) + Tolerance &&
                    IsLineFree(standingTanks, place, point))
                    target = point;
            }

            return target;
        }

        // The direction for TankDrive::moveDirection. The length is 1.
        glm::vec2 ChooseDirection(glm::vec2 way, float heading, float speed)
        {
            // An order to the back would let the tank drive the whole way backwards. To the side it turns on the spot.
            constexpr float LargestTurn = glm::radians(89.0f);

            // While it drives, a turn to the side would nearly stop it. With a smaller one it goes on in an arc.
            constexpr float DrivingSpeed = 2.0f; // In meters per second
            constexpr float WidestCurve = glm::radians(100.0f);
            constexpr float LargestDrivingTurn = glm::radians(45.0f);

            const float turn = Core::CalculateTurn(heading, std::atan2(-way.x, -way.y));
            const bool isCurve = speed > DrivingSpeed && std::abs(turn) < WidestCurve;
            const float largestTurn = isCurve ? LargestDrivingTurn : LargestTurn;
            const float wantedHeading = heading + std::clamp(turn, -largestTurn, largestTurn);

            return glm::vec2(-std::sin(wantedHeading), std::cos(wantedHeading));
        }

        // The share of the full speed at which the tank can still stop softly at the end.
        float CalculateSpeedShare(float restLength, const TankHandling& handling)
        {
            constexpr float BrakingShare = 0.35f;
            constexpr float LowestShare = 0.15f;

            const float speed = std::sqrt(2.0f * restLength * handling.braking * BrakingShare);

            return std::clamp(speed / handling.maxSpeed, LowestShare, 1.0f);
        }

        // Many things break at once when tanks fight, but a tank does not need to search in every tick.
        bool ShouldSearch(const WayDriving& driving, const DrivingMap& map, std::span<const FootprintPart> standingTanks,
                          glm::vec2 place)
        {
            constexpr float ShortestPause = 1.0f; // In seconds
            constexpr float LongPause = 3.0f;     // While somebody stands in the way
            constexpr float FarthestOff = 2.0f;   // In meters
            constexpr float LookAhead = 12.0f;

            if (driving.isSearchNeeded)
                return true;
            if (driving.timeSinceSearch < ShortestPause)
                return false;
            if (driving.waitingPlace.has_value())
                return driving.mapVersion != map.GetVersion(); // Beside the way
            if (driving.isBlockedByTank)
                return driving.timeSinceSearch > LongPause;
            if (driving.way.points.empty())
                return driving.mapVersion != map.GetVersion();

            // The end counts by itself: the way may lead right up to a tank.
            const float length = std::min(CalculateLength(driving.way) - driving.passedLength, LookAhead);
            for (float ahead = 1.0f; ahead < length; ahead += 1.0f)
                if (!IsLineFree(standingTanks, FindPoint(driving.way, driving.passedLength + ahead - 1.0f),
                                FindPoint(driving.way, driving.passedLength + ahead)))
                    return true;

            return driving.mapVersion != map.GetVersion() ||
                   glm::distance(place, FindPoint(driving.way, driving.passedLength)) > FarthestOff;
        }

        // Around the tanks that stand on the level.
        void Search(WayDriving& driving, const DrivingMap& map, const TankInTraffic& tank,
                    std::span<const TankInTraffic> traffic)
        {
            constexpr float NearDistance = 15.0f;
            constexpr float TankDistance = 3.0f;
            constexpr float GoalDistance = 5.0f; // So near to a goal that another tank has taken, the way is done

            bool hasMovingTanks = false;
            std::vector<FootprintPart> shapes;
            for (const TankInTraffic& other : traffic)
            {
                const bool isAvoided = driving.isAvoidingAll && glm::distance(other.place, tank.place) < NearDistance;
                if (other.tank == tank.tank || (!other.isParked && !other.isWaiting && !isAvoided))
                    continue;
                shapes.push_back(CreateFootprint(other));
                hasMovingTanks |= !other.isParked;
            }

            driving.isBlockedByTank = false;
            if (shapes.empty())
                driving.way = FindWay(map, tank.place, driving.goal);
            else
            {
                DrivingMap mapWithTanks = map;
                for (const FootprintPart& shape : shapes)
                    mapWithTanks.Add(Hindrance::Closed, shape);
                driving.way = FindWay(mapWithTanks, tank.place, driving.goal);

                const bool isAtGoal =
                    !driving.way.points.empty() && glm::distance(driving.way.points.back(), driving.goal) < GoalDistance;
                if (!driving.way.isComplete && !isAtGoal)
                    if (Way freeWay = FindWay(map, tank.place, driving.goal); freeWay.isComplete)
                    {
                        // Those who drive will be gone sooner or later.
                        driving.isBlockedByTank = !hasMovingTanks;
                        if (hasMovingTanks || driving.way.points.empty())
                            driving.way = std::move(freeWay);
                    }
            }
            if (!driving.isBlockedByTank)
                driving.waitedTime = 0.0f;

            // Beside a tank there is no need to come as near as possible.
            const bool isEndAtTank =
                !shapes.empty() && !driving.way.points.empty() && !IsLineFree(shapes, driving.way.points.back(), driving.goal);
            driving.arrivalDistance = isEndAtTank || driving.isBlockedByTank ? TankDistance : ArrivalDistance;

            driving.passedLength = 0.0f;
            driving.isSearchNeeded = false;
            driving.isAvoidingAll = false;
            driving.timeSinceSearch = 0.0f;
            driving.mapVersion = map.GetVersion();
        }

        // Where the tank has to wait because a bridge on its way belongs to somebody else: at the right side of the way, so
        // that the others can leave the bridge. Those who come later wait behind it.
        std::optional<glm::vec2> ChooseWaitingPlace(const entt::registry& registry, const WayDriving& driving,
                                                    const DrivingMap& map, const TankInTraffic& tank,
                                                    std::span<const World::Bridge> bridges)
        {
            constexpr float WaitingDistance = 11.0f; // From the bridge
            constexpr float QueueDistance = 6.0f;
            constexpr float SideDistance = 3.5f;
            constexpr int LongestQueue = 5;

            if (bridges.empty() || registry.all_of<BridgeClaim>(tank.tank))
                return std::nullopt;

            std::vector<glm::vec2> rest = CollectRest(driving.way, driving.passedLength);
            rest.insert(rest.begin(), tank.place);
            const std::optional<BridgeAhead> ahead = FindBridgeAhead(rest, bridges, false);
            if (!ahead.has_value() || ahead->distance == 0.0f)
                return std::nullopt; // On the bridge nobody waits
            if (driving.waitingPlace.has_value())
                return driving.waitingPlace;

            const float bridgeLength = driving.passedLength + ahead->distance;
            const glm::vec2 bridgeStart = FindPoint(driving.way, bridgeLength);
            const glm::vec2 outwards = glm::normalize(bridgeStart - bridges[ahead->bridge].place);
            for (int number = 0; number < LongestQueue; ++number)
            {
                // A tank that is nearer already has to go away from the bridge.
                const float distance = WaitingDistance + static_cast<float>(number) * QueueDistance;
                const bool isOnWay = distance <= ahead->distance;
                const glm::vec2 beforeBridge =
                    isOnWay ? FindPoint(driving.way, bridgeLength - distance) : bridgeStart + outwards * distance;
                const glm::vec2 forward = glm::normalize(bridgeStart - beforeBridge);
                const glm::vec2 beside = beforeBridge + glm::vec2(-forward.y, forward.x) * SideDistance;
                const glm::vec2 place = CalculateLineCost(map, beforeBridge, beside) != ClosedLine ? beside : beforeBridge;
                const bool isTaken =
                    std::ranges::any_of(registry.view<const WayDriving>().each(),
                                        [&](const auto& other)
                                        {
                                            const auto& [otherTank, otherDriving] = other;

                                            return otherTank != tank.tank && otherDriving.waitingPlace.has_value() &&
                                                   glm::distance(*otherDriving.waitingPlace, place) < QueueDistance * 0.9f;
                                        });
                if (isTaken)
                    continue;
                if (CalculateLineCost(map, tank.place, place) != ClosedLine)
                    return place;
                if (isOnWay)
                    return std::nullopt; // Behind a corner. The tank follows its way until it can drive straight there
            }

            return tank.place;
        }

        // Notices that a tank does not get where it wants, and then lets it drive back.
        void GetFree(WayDriving& driving, const TankInTraffic& tank, std::span<const TankInTraffic> traffic, bool isWaiting,
                     float seconds)
        {
            constexpr float NecessaryWay = 0.5f; // In meters
            constexpr float Patience = 2.0f;     // In seconds
            constexpr float LongPatience = 5.0f; // While another one, who gives way, tries it
            constexpr float RetreatDuration = 0.9f;
            constexpr float NearDistance = 7.0f;

            if (driving.retreatTime > 0.0f)
            {
                driving.retreatTime -= seconds;
                if (driving.retreatTime <= 0.0f)
                {
                    driving.isSearchNeeded = true;
                    driving.isAvoidingAll = true;
                }
                return;
            }

            if (isWaiting || glm::distance(tank.place, driving.restPlace) > NecessaryWay)
            {
                driving.restPlace = tank.place;
                driving.restTime = 0.0f;
                return;
            }

            driving.restTime += seconds;
            const bool isOtherGivingWay = std::ranges::any_of(traffic,
                                                              [&tank](const TankInTraffic& other)
                                                              {
                                                                  return other.tank != tank.tank && GivesWay(other, tank) &&
                                                                         glm::distance(other.place, tank.place) < NearDistance;
                                                              });
            if (driving.restTime > (isOtherGivingWay ? LongPatience : Patience))
            {
                driving.restTime = 0.0f;
                driving.retreatTime = RetreatDuration;
            }
        }
    }

    std::vector<glm::vec2> CollectRest(const Way& way, float passedLength)
    {
        std::vector<glm::vec2> rest;
        float length = 0.0f;
        for (std::size_t index = 1; index < way.points.size(); ++index)
        {
            length += glm::distance(way.points[index - 1], way.points[index]);
            if (length > passedLength)
                rest.push_back(way.points[index]);
        }

        return rest;
    }

    void SteerAlongWays(entt::registry& registry, const DrivingMap& map, std::span<const World::Bridge> bridges, float seconds)
    {
        const std::vector<TankInTraffic> traffic = CollectTraffic(registry);
        ShareBridges(registry, traffic, bridges);

        std::vector<entt::entity> arrived;
        bool isSearchAllowed = true; // Only one in a tick, so many tanks together do not hold up a picture
        for (const TankInTraffic& tank : traffic)
        {
            if (!tank.isOnWay)
                continue;

            auto [driving, drive] = registry.get<WayDriving, TankDrive>(tank.tank);
            std::vector<FootprintPart> standingTanks;
            for (const TankInTraffic& other : traffic)
                if (other.tank != tank.tank && (other.isParked || other.isWaiting))
                    standingTanks.push_back(CreateFootprint(other));

            driving.timeSinceSearch += seconds;
            if (isSearchAllowed && ShouldSearch(driving, map, standingTanks, tank.place))
            {
                Search(driving, map, tank, traffic);
                isSearchAllowed = false;
            }

            if (driving.isSearchNeeded)
                continue; // For some ticks at most. A tank that is driving goes straight on

            drive.moveDirection = glm::vec2(0.0f);
            if (driving.way.points.empty())
            {
                arrived.push_back(tank.tank);
                continue;
            }

            driving.passedLength = FindPassedLength(driving, tank.place);
            const float restLength = CalculateLength(driving.way) - driving.passedLength;
            const bool isAtEnd = restLength < driving.arrivalDistance &&
                                 glm::distance(tank.place, driving.way.points.back()) < driving.arrivalDistance + 0.2f;
            if (isAtEnd && !driving.isBlockedByTank)
            {
                arrived.push_back(tank.tank);
                continue;
            }
            if (isAtEnd)
                driving.waitedTime += seconds;

            driving.waitingPlace = ChooseWaitingPlace(registry, driving, map, tank, bridges);
            driving.bridgeTime = driving.waitingPlace.has_value() ? driving.bridgeTime + seconds : 0.0f;
            const bool wasRetreating = driving.retreatTime > 0.0f;
            GetFree(driving, tank, traffic, isAtEnd || driving.waitingPlace.has_value(), seconds);

            // Beside a rock there may be no room to turn for the last meter.
            constexpr float NearEnd = 2.0f;
            if (!wasRetreating && driving.retreatTime > 0.0f && restLength < NearEnd && !driving.isBlockedByTank)
            {
                arrived.push_back(tank.tank);
                continue;
            }

            const glm::vec2 front(-std::sin(tank.heading), -std::cos(tank.heading));
            Course wanted{.direction = front};
            if (driving.retreatTime > 0.0f)
                wanted = Course{.direction = -front, .speedShare = 1.0f, .isBackwards = true};
            else if (driving.waitingPlace.has_value())
            {
                constexpr float NecessaryDistance = 1.0f;

                if (const float distance = glm::distance(tank.place, *driving.waitingPlace); distance > NecessaryDistance)
                    wanted = Course{.direction = (*driving.waitingPlace - tank.place) / distance,
                                    .speedShare = CalculateSpeedShare(distance, drive.handling)};
            }
            else if (!isAtEnd)
            {
                const glm::vec2 way = ChooseTarget(driving, map, standingTanks, tank.place) - tank.place;
                if (glm::length(way) > 0.0f)
                    wanted.direction = glm::normalize(way);
                wanted.speedShare = driving.isPassing ? 1.0f : CalculateSpeedShare(restLength, drive.handling);
            }

            const Course course = ChooseCourse(tank, wanted, drive.handling, traffic, map, driving.lastTurn);
            const glm::vec2 direction = course.isBackwards ? glm::vec2(course.direction.x, -course.direction.y)
                                                           : ChooseDirection(course.direction, tank.heading, drive.speed);
            drive.moveDirection = direction * course.speedShare;
        }

        registry.remove<WayDriving>(arrived.begin(), arrived.end());
    }
}
