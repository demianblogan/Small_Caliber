#include "Gameplay/WayDriving.h"

#include "Core/Math/Angle.h"
#include "Gameplay/TankDriving.h"
#include "World/Components.h"

#include <glm/common.hpp>
#include <glm/geometric.hpp>
#include <glm/trigonometric.hpp>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <vector>

namespace SmallCaliber::Gameplay
{
    namespace
    {
        constexpr float StepLength = 0.25f; // In meters, for looking along a way

        // The point after so many meters of the way, or its end.
        glm::vec2 FindPoint(const Way& way, float length)
        {
            for (std::size_t index = 1; index < way.points.size(); ++index)
            {
                const float pieceLength = glm::distance(way.points[index - 1], way.points[index]);
                if (length < pieceLength)
                    return glm::mix(way.points[index - 1], way.points[index], length / pieceLength);

                length -= pieceLength;
            }

            return way.points.back();
        }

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

        // The farthest point ahead to which the tank can drive straight without leaving the good ground of its way.
        glm::vec2 ChooseTarget(const WayDriving& driving, const DrivingMap& map, glm::vec2 place)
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
                        wayCost + glm::distance(place, FindPoint(driving.way, driving.passedLength)) + Tolerance)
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
        bool ShouldSearch(const WayDriving& driving, const DrivingMap& map, glm::vec2 place)
        {
            constexpr float ShortestPause = 1.0f; // In seconds
            constexpr float FarthestOff = 2.0f;   // In meters

            if (driving.isSearchNeeded)
                return true;
            if (driving.timeSinceSearch < ShortestPause)
                return false;

            return driving.mapVersion != map.GetVersion() ||
                   glm::distance(place, FindPoint(driving.way, driving.passedLength)) > FarthestOff;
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

    void SteerAlongWays(entt::registry& registry, const DrivingMap& map, float seconds)
    {
        constexpr float ArrivalDistance = 0.3f;

        std::vector<entt::entity> arrived;
        bool isSearchAllowed = true; // Only one in a tick, so many tanks together do not hold up a picture
        for (const auto [tank, driving, drive, placement] :
             registry.view<WayDriving, TankDrive, const World::Placement>().each())
        {
            const glm::vec2 place(placement.position.x, placement.position.z);
            driving.timeSinceSearch += seconds;
            if (isSearchAllowed && ShouldSearch(driving, map, place))
            {
                driving.way = FindWay(map, place, driving.goal);
                driving.passedLength = 0.0f;
                driving.isSearchNeeded = false;
                driving.timeSinceSearch = 0.0f;
                driving.mapVersion = map.GetVersion();
                isSearchAllowed = false;
            }

            if (driving.isSearchNeeded)
                continue; // For some ticks at most. A tank that is driving goes straight on

            drive.moveDirection = glm::vec2(0.0f);
            if (driving.way.points.empty())
            {
                arrived.push_back(tank);
                continue;
            }

            driving.passedLength = FindPassedLength(driving, place);
            const float restLength = CalculateLength(driving.way) - driving.passedLength;
            const glm::vec2 end = driving.way.points.back();
            if (restLength < ArrivalDistance && glm::distance(place, end) < DrivingMap::CellSize)
            {
                arrived.push_back(tank);
                continue;
            }

            const glm::vec2 target = ChooseTarget(driving, map, place);
            const float speedShare = driving.isPassing ? 1.0f : CalculateSpeedShare(restLength, drive.handling);
            drive.moveDirection = ChooseDirection(target - place, placement.heading, drive.speed) * speedShare;
        }

        registry.remove<WayDriving>(arrived.begin(), arrived.end());
    }
}
