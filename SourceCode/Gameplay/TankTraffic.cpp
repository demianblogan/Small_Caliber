#include "Gameplay/TankTraffic.h"

#include "Core/Math/Angle.h"
#include "Gameplay/GroundShapes.h"
#include "Gameplay/WayDriving.h"
#include "World/Components.h"

#include <glm/common.hpp>
#include <glm/geometric.hpp>
#include <glm/trigonometric.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <utility>

namespace SmallCaliber::Gameplay
{
    namespace
    {
        constexpr float NeighborDistance = 18.0f; // Tanks farther away do not matter

        // Two circles cover a hull well enough. This far are they from the middle of the tank, to the front and to the rear.
        constexpr float CircleOffset = 0.95f;

        glm::vec2 CalculateFront(float heading)
        {
            return glm::vec2(-std::sin(heading), -std::cos(heading)); // Up on the screen is -Z
        }

        float CalculateHeading(glm::vec2 front)
        {
            return std::atan2(-front.x, -front.y);
        }

        // Between the nearest two circles of both tanks.
        float CalculateDistance(glm::vec2 place, glm::vec2 front, glm::vec2 otherPlace, glm::vec2 otherFront)
        {
            float shortest = std::numeric_limits<float>::max();
            for (const float side : {-CircleOffset, CircleOffset})
                for (const float otherSide : {-CircleOffset, CircleOffset})
                    shortest = std::min(shortest, glm::distance(place + front * side, otherPlace + otherFront * otherSide));

            return shortest;
        }

        struct Neighbor
        {
            const TankInTraffic* tank = nullptr;
            glm::vec2 front{0.0f}; // Its direction
            float distance = 0.0f; // Now
            float horizon = 0.0f;  // Collisions after so many seconds do not matter yet
        };

        // Drives the course in thoughts, while all others go on as they do. Returns how bad the first collision is: 0 for
        // none, more the sooner it comes.
        float RateCollision(const TankInTraffic& tank, const Course& course, const TankHandling& handling,
                            std::span<const Neighbor> neighbors, const DrivingMap& map, bool isMapChecked)
        {
            constexpr float StepTime = 0.125f;        // In seconds
            constexpr float LongestTime = 2.5f;       // The longest horizon
            constexpr float GroundHorizon = 1.25f;    // For what stands around
            constexpr float NecessaryDistance = 3.0f; // Between the circles, their width and a little room
            constexpr float TouchDistance = 2.75f;    // Beside another tank there has to be less room, or none could turn
            constexpr float Approach = 0.05f;         // Who touches another tank may drive away from it
            constexpr float HighestCost = 4.0f;

            const auto rate = [](float time, float horizon) { return HighestCost * (1.0f - time / horizon); };
            const float fullSpeed = course.isBackwards ? -handling.reverseSpeed : handling.maxSpeed;
            const float wantedHeading = CalculateHeading(course.isBackwards ? -course.direction : course.direction);
            bool wasOnOpenGround = !map.IsClosed(map.FindCell(tank.place));

            glm::vec2 place = tank.place;
            float heading = tank.heading;
            for (float time = StepTime; time <= LongestTime; time += StepTime)
            {
                const float maxTurn = handling.turnSpeed * StepTime;
                if (course.speedShare > 0.0f)
                    heading += std::clamp(Core::CalculateTurn(heading, wantedHeading), -maxTurn, maxTurn);
                const float alignment = std::max(std::cos(Core::CalculateTurn(heading, wantedHeading)), 0.0f);
                const glm::vec2 front = CalculateFront(heading);
                place += front * (fullSpeed * course.speedShare * alignment * alignment * StepTime);

                if (isMapChecked && time < GroundHorizon)
                {
                    const glm::ivec2 cell = map.FindCell(place);
                    const bool isOpen = map.IsOnMap(cell) && !map.IsClosed(cell);
                    if (!isOpen && wasOnOpenGround)
                        return rate(time, GroundHorizon);
                    wasOnOpenGround = isOpen;
                }
                for (const Neighbor& neighbor : neighbors)
                {
                    if (time > neighbor.horizon)
                        continue;

                    // So far from each other no circles can touch, and that is how it mostly is.
                    constexpr float SafeDistance = NecessaryDistance + 2.0f * CircleOffset;
                    const glm::vec2 otherPlace = neighbor.tank->place + neighbor.front * (neighbor.tank->speed * time);
                    const glm::vec2 way = otherPlace - place;
                    if (glm::dot(way, way) > SafeDistance * SafeDistance)
                        continue;

                    const float distance = CalculateDistance(place, front, otherPlace, neighbor.front);
                    const bool isBeside = neighbor.distance < NecessaryDistance * 1.1f;
                    if (distance < (isBeside ? std::min(TouchDistance, neighbor.distance - Approach) : NecessaryDistance))
                        return rate(time, neighbor.horizon);
                }
            }

            return 0.0f;
        }

        bool IsNearBridge(const World::Bridge& bridge, glm::vec2 place)
        {
            constexpr float Room = 2.5f; // At both ends: the rear is not on it any more

            const glm::vec2 way = glm::abs(World::FindPlaceOnBridge(bridge, place));

            return way.x < bridge.length * 0.5f + Room && way.y < bridge.width * 0.5f;
        }
    }

    std::vector<TankInTraffic> CollectTraffic(const entt::registry& registry)
    {
        constexpr float StandingSpeed = 0.2f;

        std::vector<TankInTraffic> tanks;
        for (const auto [tank, drive, placement] : registry.view<const TankDrive, const World::Placement>().each())
        {
            const WayDriving* driving = registry.try_get<const WayDriving>(tank);
            const bool isOnWay = driving != nullptr;
            const bool isStanding = std::abs(drive.speed) < StandingSpeed;
            tanks.push_back(TankInTraffic{.tank = tank,
                                          .place = glm::vec2(placement.position.x, placement.position.z),
                                          .heading = placement.heading,
                                          .speed = drive.speed,
                                          .isOnWay = isOnWay,
                                          .isParked = !isOnWay && isStanding,
                                          .isWaiting = isOnWay && isStanding && driving->waitingPlace.has_value()});
        }

        return tanks;
    }

    FootprintPart CreateFootprint(const TankInTraffic& tank)
    {
        constexpr glm::vec2 HullSize(2.6f, 4.4f); // A little larger than those of the tanks

        return FootprintPart{.middle = tank.place, .size = HullSize, .heading = tank.heading};
    }

    bool GivesWay(const TankInTraffic& tank, const TankInTraffic& other)
    {
        return tank.isOnWay && (!other.isOnWay || other.tank < tank.tank);
    }

    Course ChooseCourse(const TankInTraffic& tank, const Course& wanted, const TankHandling& handling,
                        std::span<const TankInTraffic> traffic, const DrivingMap& map, float& lastTurn)
    {
        constexpr float LongHorizon = 2.5f;  // In seconds
        constexpr float ShortHorizon = 1.6f; // The others give way, so there is no hurry
        constexpr float LeftCost = 0.15f;
        constexpr float ChangeCost = 0.1f; // For every radian

        std::vector<Neighbor> neighbors;
        const glm::vec2 front = CalculateFront(tank.heading);
        for (const TankInTraffic& other : traffic)
            if (other.tank != tank.tank && glm::distance(other.place, tank.place) < NeighborDistance)
            {
                const glm::vec2 otherFront = CalculateFront(other.heading);
                neighbors.push_back(Neighbor{.tank = &other,
                                             .front = otherFront,
                                             .distance = CalculateDistance(tank.place, front, other.place, otherFront),
                                             .horizon = GivesWay(tank, other) ? LongHorizon : ShortHorizon});
            }
        const float wantedCollision = neighbors.empty() ? 0.0f : RateCollision(tank, wanted, handling, neighbors, map, false);
        if (wantedCollision == 0.0f)
        {
            lastTurn = 0.0f;
            return wanted;
        }

        Course best = wanted;
        float lowestCost = wantedCollision + ChangeCost * std::abs(lastTurn);
        float bestTurn = 0.0f;
        const auto getVelocity = [](const Course& course) { return course.direction * course.speedShare; };
        const auto compare = [&](const Course& course, float turn)
        {
            float cost = glm::distance(getVelocity(course), getVelocity(wanted)) + ChangeCost * std::abs(turn - lastTurn);
            if (turn > 0.0f)
                cost += LeftCost;
            if (cost >= lowestCost)
                return; // Before the expensive part

            cost += RateCollision(tank, course, handling, neighbors, map, true);
            if (cost < lowestCost)
            {
                lowestCost = cost;
                best = course;
                bestTurn = turn;
            }
        };

        compare(Course{.direction = wanted.direction, .speedShare = 0.0f, .isBackwards = wanted.isBackwards}, 0.0f);
        // Who only waits moves slowly.
        const float fullShare = wanted.speedShare > 0.0f ? wanted.speedShare : 0.5f;
        for (const float angle : {0.0f, 15.0f, 30.0f, 45.0f, 60.0f, 80.0f})
            for (const float side : {-1.0f, 1.0f})
                for (const float share : {1.0f, 0.5f, 0.25f})
                {
                    const float turn = glm::radians(angle) * side;
                    compare(Course{.direction = Core::TurnOnGround(wanted.direction, turn),
                                   .speedShare = fullShare * share,
                                   .isBackwards = wanted.isBackwards},
                            turn);
                    if (angle < 60.0f)
                        compare(
                            Course{.direction = Core::TurnOnGround(-front, turn), .speedShare = share, .isBackwards = true},
                            turn);
                }
        lastTurn = bestTurn;

        return best;
    }

    bool IsNarrowPlace(const DrivingMap& map, glm::vec2 place, glm::vec2 direction)
    {
        constexpr float NecessaryWidth = 3.0f; // For the middles of two tanks beside each other
        constexpr float StepLength = 0.5f;

        // To both sides until something is in the way.
        const glm::vec2 side(-direction.y, direction.x);
        float width = 0.0f;
        for (const float sign : {-1.0f, 1.0f})
            for (float distance = StepLength; distance <= NecessaryWidth; distance += StepLength)
            {
                const glm::ivec2 cell = map.FindCell(place + side * (distance * sign));
                if (!map.IsOnMap(cell) || map.IsClosed(cell))
                    break;
                width += StepLength;
            }

        return width < NecessaryWidth;
    }

    std::optional<PassageAhead> FindPassageAhead(std::span<const glm::vec2> way, std::span<const World::Bridge> bridges,
                                                 const DrivingMap& map)
    {
        constexpr float Farthest = 18.0f;    // For its beginning
        constexpr float LongestLane = 60.0f; // Two tanks do not see each other any farther
        constexpr float StepLength = 0.5f;
        constexpr float ShortestGap = 3.0f; // Between two narrow places that count as one
        constexpr float EndLength = 1.0f;   // Of a bridge

        const auto findBridge = [&](glm::vec2 place) -> std::optional<std::size_t>
        {
            for (std::size_t index = 0; index < bridges.size(); ++index)
            {
                const glm::vec2 offset = glm::abs(World::FindPlaceOnBridge(bridges[index], place));
                if (offset.x < bridges[index].length * 0.5f - EndLength && offset.y < bridges[index].width * 0.5f)
                    return index;
            }

            return std::nullopt;
        };

        std::optional<PassageAhead> ahead;
        float passed = 0.0f;
        float lastNarrow = 0.0f;
        for (std::size_t index = 1; index < way.size(); ++index)
        {
            const float length = glm::distance(way[index - 1], way[index]);
            if (length == 0.0f)
                continue;

            const glm::vec2 direction = (way[index] - way[index - 1]) / length;
            for (float along = 0.0f; along < length; along += StepLength)
            {
                const float distance = passed + along;
                if (ahead.has_value() ? distance > lastNarrow + ShortestGap || distance > ahead->distance + LongestLane
                                      : distance > Farthest)
                    return ahead;

                const glm::vec2 place = way[index - 1] + direction * along;
                if (const std::optional<std::size_t> bridge = findBridge(place); bridge.has_value())
                {
                    // Its real ends, so that all tanks speak of the same place. What is narrow before it belongs to it.
                    const World::Bridge& found = bridges[*bridge];
                    glm::vec2 half = glm::vec2(std::cos(found.heading), -std::sin(found.heading)) * (found.length * 0.5f);
                    if (glm::dot(half, direction) < 0.0f)
                        half = -half;

                    return PassageAhead{.passage = {.start = found.place - half, .end = found.place + half, .bridge = bridge},
                                        .distance =
                                            ahead.has_value() ? ahead->distance : std::max(distance - EndLength, 0.0f)};
                }
                if (!IsNarrowPlace(map, place, direction))
                    continue;

                if (!ahead.has_value())
                    ahead = PassageAhead{.passage = {.start = place}, .distance = distance};
                ahead->passage.end = place;
                lastNarrow = distance;
            }
            passed += length;
        }

        return ahead;
    }

    void SharePassages(entt::registry& registry, std::span<TankInTraffic> traffic, std::span<const World::Bridge> bridges,
                       const DrivingMap& map)
    {
        constexpr float SamePlaceDistance = 3.0f;
        constexpr float LongestConvoyTime = 6.0f; // In seconds. Then those on the other side have their turn

        struct Request
        {
            entt::entity tank = entt::null;
            Passage passage;
            float distance = 0.0f;
            float waitedTime = 0.0f;
        };

        const auto isInside = [&](const Passage& passage, glm::vec2 place)
        {
            return passage.bridge.has_value()
                       ? IsNearBridge(bridges[*passage.bridge], place)
                       : Gameplay::CalculateDistance(place, passage.start, passage.end) < SamePlaceDistance;
        };
        const auto areInConflict = [&](const Passage& first, const Passage& second)
        {
            if (first.bridge.has_value() || second.bridge.has_value())
                return first.bridge == second.bridge;

            const bool isSamePlace =
                std::min({Gameplay::CalculateDistance(first.start, second.start, second.end),
                          Gameplay::CalculateDistance(first.end, second.start, second.end),
                          Gameplay::CalculateDistance(second.start, first.start, first.end)}) < SamePlaceDistance;

            return isSamePlace && glm::dot(first.end - first.start, second.end - second.start) < 0.0f;
        };

        std::vector<Request> requests;
        for (TankInTraffic& tank : traffic)
        {
            const WayDriving* driving = registry.try_get<const WayDriving>(tank.tank);
            std::optional<PassageAhead>& ahead = tank.passage;
            if (driving != nullptr && !driving->way.points.empty())
            {
                std::vector<glm::vec2> rest = CollectRest(driving->way, driving->passedLength);
                rest.insert(rest.begin(), tank.place);
                ahead = FindPassageAhead(rest, bridges, map);
            }

            // A tank that has just got another goal has no way yet, and keeps its claim until then.
            if (const PassageClaim* claim = registry.try_get<const PassageClaim>(tank.tank); claim != nullptr)
            {
                const bool isSearching = driving != nullptr && driving->isSearchNeeded;
                const bool isAhead = ahead.has_value() && ahead->passage.bridge == claim->passage.bridge &&
                                     glm::distance(ahead->passage.start, claim->passage.start) < SamePlaceDistance;
                if (isSearching || isAhead || isInside(claim->passage, tank.place))
                    continue;
                registry.remove<PassageClaim>(tank.tank);
            }
            if (ahead.has_value())
                requests.push_back(Request{.tank = tank.tank,
                                           .passage = ahead->passage,
                                           .distance = ahead->distance,
                                           .waitedTime = driving->passageTime});
        }

        std::ranges::sort(requests, {},
                          [](const Request& request) { return std::pair(-request.waitedTime, request.distance); });
        for (const Request& request : requests)
        {
            const bool isOccupied =
                std::ranges::any_of(traffic,
                                    [&](const TankInTraffic& other)
                                    {
                                        if (other.tank == request.tank)
                                            return false;
                                        if (request.passage.bridge.has_value() && isInside(request.passage, other.place))
                                            return true;

                                        const PassageClaim* claim = registry.try_get<const PassageClaim>(other.tank);
                                        return claim != nullptr && areInConflict(request.passage, claim->passage);
                                    });
            const bool isTurnOfOthers =
                request.distance > 0.0f && std::ranges::any_of(requests,
                                                               [&](const Request& other)
                                                               {
                                                                   return other.waitedTime > request.waitedTime &&
                                                                          other.waitedTime > LongestConvoyTime &&
                                                                          areInConflict(request.passage, other.passage);
                                                               });
            if (!isOccupied && !isTurnOfOthers)
                registry.emplace<PassageClaim>(request.tank, PassageClaim{.passage = request.passage});
        }
    }
}
