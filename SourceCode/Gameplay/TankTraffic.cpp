#include "Gameplay/TankTraffic.h"

#include "Core/Math/Angle.h"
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

        glm::vec2 CalculateFront(float heading)
        {
            return glm::vec2(-std::sin(heading), -std::cos(heading)); // Up on the screen is -Z
        }

        float CalculateHeading(glm::vec2 front)
        {
            return std::atan2(-front.x, -front.y);
        }

        // Two circles cover a hull well enough. Returns the distance between the nearest two of both tanks.
        float CalculateDistance(glm::vec2 place, glm::vec2 front, glm::vec2 otherPlace, glm::vec2 otherFront)
        {
            constexpr float CircleOffset = 0.95f; // From the middle of the tank to the front and to the rear

            float shortest = std::numeric_limits<float>::max();
            for (const float side : {-CircleOffset, CircleOffset})
                for (const float otherSide : {-CircleOffset, CircleOffset})
                    shortest = std::min(shortest, glm::distance(place + front * side, otherPlace + otherFront * otherSide));

            return shortest;
        }

        struct Neighbor
        {
            const TankInTraffic* tank = nullptr;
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

                    const TankInTraffic& other = *neighbor.tank;
                    const glm::vec2 otherFront = CalculateFront(other.heading);
                    const float distance =
                        CalculateDistance(place, front, other.place + otherFront * (other.speed * time), otherFront);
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
        for (const TankInTraffic& other : traffic)
            if (other.tank != tank.tank && glm::distance(other.place, tank.place) < NeighborDistance)
                neighbors.push_back(Neighbor{.tank = &other,
                                             .distance = CalculateDistance(tank.place, CalculateFront(tank.heading),
                                                                           other.place, CalculateFront(other.heading)),
                                             .horizon = GivesWay(tank, other) ? LongHorizon : ShortHorizon});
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
                        compare(Course{.direction = Core::TurnOnGround(-CalculateFront(tank.heading), turn),
                                       .speedShare = share,
                                       .isBackwards = true},
                                turn);
                }
        lastTurn = bestTurn;

        return best;
    }

    std::optional<BridgeAhead> FindBridgeAhead(std::span<const glm::vec2> way, std::span<const World::Bridge> bridges,
                                               bool hasClaim)
    {
        constexpr float Farthest = 18.0f;
        constexpr float StepLength = 0.5f;
        constexpr float EndLength = 1.0f;
        const float ignoredLength = hasClaim ? 0.0f : EndLength;

        const auto find = [&](glm::vec2 place)
        {
            return std::ranges::find_if(bridges,
                                        [&](const World::Bridge& bridge)
                                        {
                                            const glm::vec2 offset = glm::abs(World::FindPlaceOnBridge(bridge, place));

                                            return offset.x < bridge.length * 0.5f - ignoredLength &&
                                                   offset.y < bridge.width * 0.5f;
                                        });
        };

        float passed = 0.0f;
        for (std::size_t index = 1; index < way.size() && passed < Farthest; ++index)
        {
            const float length = glm::distance(way[index - 1], way[index]);
            for (float along = 0.0f; along < length && passed + along < Farthest; along += StepLength)
                if (const auto bridge = find(glm::mix(way[index - 1], way[index], along / length)); bridge != bridges.end())
                    return BridgeAhead{.bridge = static_cast<std::size_t>(bridge - bridges.begin()),
                                       .distance = passed + along};
            passed += length;
        }

        return std::nullopt;
    }

    void ShareBridges(entt::registry& registry, std::span<const TankInTraffic> traffic, std::span<const World::Bridge> bridges)
    {
        struct Request
        {
            entt::entity tank = entt::null;
            BridgeAhead ahead;
            float waitedTime = 0.0f;
        };

        if (bridges.empty())
            return;

        std::vector<Request> requests;
        for (const TankInTraffic& tank : traffic)
        {
            std::optional<BridgeAhead> ahead;
            if (const WayDriving* driving = registry.try_get<const WayDriving>(tank.tank);
                driving != nullptr && !driving->way.points.empty())
            {
                std::vector<glm::vec2> rest = CollectRest(driving->way, driving->passedLength);
                rest.insert(rest.begin(), tank.place);
                ahead = FindBridgeAhead(rest, bridges, registry.all_of<BridgeClaim>(tank.tank));
            }

            // A tank that has just got another goal has no way yet, and keeps its claim until then.
            if (const BridgeClaim* claim = registry.try_get<const BridgeClaim>(tank.tank); claim != nullptr)
            {
                const bool isSearching = tank.isOnWay && registry.get<WayDriving>(tank.tank).isSearchNeeded;
                if (isSearching || IsNearBridge(bridges[claim->bridge], tank.place) ||
                    (ahead.has_value() && ahead->bridge == claim->bridge))
                    continue;
                registry.remove<BridgeClaim>(tank.tank);
            }
            if (ahead.has_value())
                requests.push_back(
                    Request{.tank = tank.tank, .ahead = *ahead, .waitedTime = registry.get<WayDriving>(tank.tank).bridgeTime});
        }

        std::ranges::sort(requests, {},
                          [](const Request& request) { return std::pair(-request.waitedTime, request.ahead.distance); });
        for (const Request& request : requests)
        {
            const std::size_t bridge = request.ahead.bridge;
            const bool isOccupied =
                std::ranges::any_of(traffic,
                                    [&](const TankInTraffic& other)
                                    {
                                        const BridgeClaim* claim = registry.try_get<const BridgeClaim>(other.tank);

                                        return other.tank != request.tank && (IsNearBridge(bridges[bridge], other.place) ||
                                                                              (claim != nullptr && claim->bridge == bridge));
                                    });
            if (!isOccupied)
                registry.emplace<BridgeClaim>(request.tank, BridgeClaim{.bridge = bridge});
        }
    }
}
