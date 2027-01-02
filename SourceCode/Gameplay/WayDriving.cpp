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
#include <array>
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

            const float length = glm::distance(from, to);
            for (const FootprintPart& tank : standingTanks)
            {
                // Most tanks stand far away from the whole line.
                const float reach = std::max(tank.radius, glm::length(tank.size) * 0.5f) + NecessaryRoom;
                if (CalculateDistance(tank.middle, from, to) > reach)
                    continue;

                for (float along = StepLength; along < length; along += StepLength)
                    if (CalculateDistance(glm::mix(from, to, along / length), tank) < NecessaryRoom)
                        return false;
            }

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

        bool IsWayFree(std::span<const FootprintPart> standingTanks, const Way& way)
        {
            for (std::size_t index = 1; index < way.points.size(); ++index)
                if (!IsLineFree(standingTanks, way.points[index - 1], way.points[index]))
                    return false;

            // The goal may be taken, although no line leads through the tank that stands there.
            return way.points.empty() ||
                   IsLineFree(standingTanks, way.points.back() - glm::vec2(StepLength), way.points.back());
        }

        float CalculateCost(const DrivingMap& map, const Way& way)
        {
            float cost = 0.0f;
            for (std::size_t index = 1; index < way.points.size(); ++index)
            {
                // The first piece begins on closed ground if the tank touches something.
                const float pieceCost = CalculateLineCost(map, way.points[index - 1], way.points[index]);
                cost += pieceCost != ClosedLine ? pieceCost : glm::distance(way.points[index - 1], way.points[index]);
            }

            return cost;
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
            driving.way = FindWay(map, tank.place, driving.goal);
            if (!IsWayFree(shapes, driving.way))
            {
                // Rather wait than drive around half of the level.
                constexpr float LongestDetour = 60.0f;

                DrivingMap mapWithTanks = map;
                for (const FootprintPart& shape : shapes)
                    mapWithTanks.Add(Hindrance::Closed, shape);
                Way detour = FindWay(mapWithTanks, tank.place, driving.goal, CalculateCost(map, driving.way) + LongestDetour);

                const bool isAtGoal =
                    !detour.points.empty() && glm::distance(detour.points.back(), driving.goal) < GoalDistance;
                const bool isBlocked = driving.way.isComplete && !detour.isComplete && !isAtGoal;

                // Those who drive will be gone sooner or later.
                driving.isBlockedByTank = isBlocked && !hasMovingTanks;
                if (!detour.points.empty() && (!isBlocked || !hasMovingTanks))
                    driving.way = std::move(detour);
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

        // Where the tank has to wait because a passage on its way is not free: at the right side of the way, so that the
        // others can get out. Those who come later wait behind it.
        std::optional<glm::vec2> ChooseWaitingPlace(const entt::registry& registry, const WayDriving& driving,
                                                    const DrivingMap& map, const TankInTraffic& tank)
        {
            constexpr std::array Distances{11.0f, 8.0f, 17.0f, 23.0f, 29.0f}; // From the passage. 8 m if 11 m are no good
            constexpr float NecessaryDistance = 5.4f;                         // From others that wait
            constexpr float SideDistance = 3.5f;

            if (registry.all_of<PassageClaim>(tank.tank))
                return std::nullopt;

            const std::optional<PassageAhead>& ahead = tank.passage;
            if (!ahead.has_value() || ahead->distance == 0.0f)
                return std::nullopt; // Inside nobody waits
            if (driving.waitingPlace.has_value())
                return driving.waitingPlace;

            const float passageLength = driving.passedLength + ahead->distance;
            const glm::vec2 start = FindPoint(driving.way, passageLength);
            const glm::vec2 along = ahead->passage.end - ahead->passage.start;
            const glm::vec2 outwards =
                glm::length(along) > 0.0f ? -glm::normalize(along) : glm::vec2(std::sin(tank.heading), std::cos(tank.heading));
            for (const float distance : Distances)
            {
                // A tank that is nearer already has to go away from the passage.
                const bool isOnWay = distance <= ahead->distance;
                const glm::vec2 before =
                    isOnWay ? FindPoint(driving.way, passageLength - distance) : start + outwards * distance;
                const glm::vec2 forward = glm::normalize(start - before);
                const glm::vec2 beside = before + glm::vec2(-forward.y, forward.x) * SideDistance;
                const glm::vec2 place = CalculateLineCost(map, before, beside) != ClosedLine ? beside : before;
                const bool isTaken =
                    std::ranges::any_of(registry.view<const WayDriving>().each(),
                                        [&](const auto& other)
                                        {
                                            const auto& [otherTank, otherDriving] = other;

                                            return otherTank != tank.tank && otherDriving.waitingPlace.has_value() &&
                                                   glm::distance(*otherDriving.waitingPlace, place) < NecessaryDistance;
                                        });
                if (isTaken || IsNarrowPlace(map, place, forward))
                    continue;
                if (CalculateLineCost(map, tank.place, place) != ClosedLine)
                    return place;
                if (isOnWay)
                    return std::nullopt; // Behind a corner. The tank follows its way until it can drive straight there
            }

            return tank.place;
        }

        // Straight back at first. A tank that is wedged between trees gets out only forward or with a turn.
        Course ChooseRetreat(const WayDriving& driving, glm::vec2 front)
        {
            struct Attempt
            {
                bool isBackwards = true;
                float turn = 0.0f;
            };

            constexpr std::array Attempts{Attempt{},
                                          Attempt{.isBackwards = false},
                                          Attempt{.turn = glm::radians(35.0f)},
                                          Attempt{.isBackwards = false, .turn = glm::radians(35.0f)},
                                          Attempt{.turn = glm::radians(-35.0f)},
                                          Attempt{.isBackwards = false, .turn = glm::radians(-35.0f)}};

            const Attempt& attempt = Attempts[driving.attempt % Attempts.size()];

            return Course{.direction = Core::TurnOnGround(attempt.isBackwards ? -front : front, attempt.turn),
                          .speedShare = 1.0f,
                          .isBackwards = attempt.isBackwards};
        }

        // Notices that a tank does not get where it wants, and then lets it drive back.
        void GetFree(WayDriving& driving, const TankInTraffic& tank, std::span<const TankInTraffic> traffic, bool isWaiting,
                     float seconds)
        {
            constexpr float NecessaryWay = 0.5f; // In meters
            constexpr float Patience = 2.0f;     // In seconds
            constexpr float LongPatience = 5.0f; // While another one, who gives way, tries it
            constexpr float RetreatDuration = 0.9f;
            constexpr float SamePlaceDistance = 1.5f;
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
                // Still at the same place: the last attempt has not helped.
                const bool isSamePlace = glm::distance(tank.place, driving.retreatPlace) < SamePlaceDistance;
                driving.attempt = isSamePlace ? driving.attempt + 1 : 0;
                driving.retreatPlace = tank.place;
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
        std::vector<TankInTraffic> traffic = CollectTraffic(registry);
        SharePassages(registry, traffic, bridges, map);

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

            driving.waitingPlace = ChooseWaitingPlace(registry, driving, map, tank);
            driving.passageTime = driving.waitingPlace.has_value() ? driving.passageTime + seconds : 0.0f;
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
                wanted = ChooseRetreat(driving, front);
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
