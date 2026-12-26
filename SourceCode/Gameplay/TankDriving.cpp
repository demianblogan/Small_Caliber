#include "Gameplay/TankDriving.h"

#include "Core/Math/Angle.h"
#include "Gameplay/TankRig.h"
#include "World/Components.h"

#include <glm/common.hpp>
#include <glm/geometric.hpp>
#include <glm/trigonometric.hpp>
#include <glm/vec3.hpp>

#include <algorithm>
#include <cmath>
#include <numbers>

namespace SmallCaliber::Gameplay
{
    namespace
    {
        // Brings a value closer to another one, but not past it.
        float Approach(float value, float goal, float maxStep)
        {
            return value + std::clamp(goal - value, -maxStep, maxStep);
        }

        // Decides whether the front or the rear leads. The turn is the one that the front would need.
        bool ShouldReverse(bool isReversing, float turn)
        {
            // The two limits differ, so that a stick of a gamepad held between them does not make the tank change its mind
            // all the time. Both are more than a quarter turn: an order to the side is always followed with the front.
            constexpr float StartAngle = glm::radians(110.0f);
            constexpr float StopAngle = glm::radians(100.0f);

            return std::abs(turn) > (isReversing ? StopAngle : StartAngle);
        }

        // Turns the hull and returns the speed that suits the rest of the turn.
        float TurnHull(TankDrive& drive, float& heading, float seconds)
        {
            const float orderedPart = std::min(glm::length(drive.moveDirection), 1.0f);
            if (orderedPart == 0.0f)
                return 0.0f;

            // The heading is 0 when the tank points up on the screen and grows counter-clockwise.
            float wantedHeading = std::atan2(-drive.moveDirection.x, drive.moveDirection.y);
            drive.isReversing = ShouldReverse(drive.isReversing, Core::CalculateTurn(heading, wantedHeading));
            if (drive.isReversing)
                wantedHeading += std::numbers::pi_v<float>;

            const float maxTurn = drive.handling.turnSpeed * seconds;
            heading += std::clamp(Core::CalculateTurn(heading, wantedHeading), -maxTurn, maxTurn);
            heading = Core::CalculateTurn(0.0f, heading); // Without full turns, or the number would grow forever

            // 1 when the hull points to where it has to, 0 from a quarter turn on. Squared, it slows down earlier.
            const float alignment = std::max(std::cos(Core::CalculateTurn(heading, wantedHeading)), 0.0f);
            const float fullSpeed = drive.isReversing ? -drive.handling.reverseSpeed : drive.handling.maxSpeed;

            return fullSpeed * orderedPart * alignment * alignment;
        }

        float ChangeSpeed(float speed, float wantedSpeed, const TankHandling& handling, float seconds)
        {
            // From forward to backwards, the tank has to stop first.
            if (speed * wantedSpeed < 0.0f)
                return Approach(speed, 0.0f, handling.braking * seconds);

            const bool isFaster = std::abs(wantedSpeed) > std::abs(speed);

            return Approach(speed, wantedSpeed, (isFaster ? handling.acceleration : handling.braking) * seconds);
        }

        // Counter-clockwise, the right side is outside and runs farther.
        void RunTracks(TankTracks& tracks, float way, float turn)
        {
            const float difference = turn * tracks.distanceFromMiddle;
            tracks.previousDistances = tracks.distances;
            tracks.distances[LeftSide] += way - difference;
            tracks.distances[RightSide] += way + difference;
        }
    }

    void DriveTanks(entt::registry& registry, World::LevelSize levelSize, float seconds)
    {
        // TODO(Physics): the collisions stop a tank at the edge of the level. Until then, its middle stays this far away.
        constexpr float EdgeDistance = 2.0f;
        const glm::vec3 farthest(levelSize.width * 0.5f - EdgeDistance, 0.0f, levelSize.depth * 0.5f - EdgeDistance);

        for (const auto [entity, drive, placement] : registry.view<TankDrive, World::Placement>().each())
        {
            const float oldHeading = placement.heading;
            const float wantedSpeed = TurnHull(drive, placement.heading, seconds);
            drive.speed = ChangeSpeed(drive.speed, wantedSpeed, drive.handling, seconds);

            if (TankTracks* tracks = registry.try_get<TankTracks>(entity); tracks != nullptr)
                RunTracks(*tracks, drive.speed * seconds, Core::CalculateTurn(oldHeading, placement.heading));

            // Up on the screen is -Z.
            const glm::vec3 forward(-std::sin(placement.heading), 0.0f, -std::cos(placement.heading));
            placement.position = glm::clamp(placement.position + forward * (drive.speed * seconds), -farthest, farthest);
        }
    }
}
