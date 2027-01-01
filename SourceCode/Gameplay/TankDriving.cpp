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

        // Changes the heading to the one after this tick and returns the speed that suits the rest of the turn.
        float TurnHull(TankDrive& drive, float& heading, float seconds)
        {
            const float orderedPart = std::min(glm::length(drive.moveDirection), 1.0f);
            if (drive.orderedHeading.has_value())
            {
                const float maxTurn = drive.handling.turnSpeed * seconds;
                heading += std::clamp(Core::CalculateTurn(heading, *drive.orderedHeading), -maxTurn, maxTurn);

                // Negative if the order leads to the side of the rear.
                const float way = glm::dot(drive.moveDirection, glm::vec2(-std::sin(heading), std::cos(heading)));
                drive.isReversing = way < 0.0f;
                const float speed = drive.isReversing ? drive.handling.reverseSpeed : drive.handling.maxSpeed;

                return speed * drive.groundSpeedShare * drive.damageSpeedShare * std::clamp(way, -1.0f, 1.0f);
            }
            if (orderedPart == 0.0f)
                return 0.0f;

            // The heading is 0 when the tank points up on the screen and grows counter-clockwise.
            float wantedHeading = std::atan2(-drive.moveDirection.x, drive.moveDirection.y);
            drive.isReversing = ShouldReverse(drive.isReversing, Core::CalculateTurn(heading, wantedHeading));
            if (drive.isReversing)
                wantedHeading += std::numbers::pi_v<float>;

            const float maxTurn = drive.handling.turnSpeed * seconds;
            heading += std::clamp(Core::CalculateTurn(heading, wantedHeading), -maxTurn, maxTurn);

            // 1 when the hull points to where it has to, 0 from a quarter turn on. Squared, it slows down earlier.
            const float alignment = std::max(std::cos(Core::CalculateTurn(heading, wantedHeading)), 0.0f);
            const float fullSpeed = drive.isReversing ? -drive.handling.reverseSpeed : drive.handling.maxSpeed;

            return fullSpeed * drive.groundSpeedShare * drive.damageSpeedShare * orderedPart * alignment * alignment;
        }

        float ChangeSpeed(float speed, float wantedSpeed, const TankHandling& handling, float seconds)
        {
            // From forward to backwards, the tank has to stop first.
            if (speed * wantedSpeed < 0.0f)
                return Approach(speed, 0.0f, handling.braking * seconds);

            const bool isFaster = std::abs(wantedSpeed) > std::abs(speed);

            return Approach(speed, wantedSpeed, (isFaster ? handling.acceleration : handling.braking) * seconds);
        }

        glm::vec3 CalculateForward(float heading)
        {
            return glm::vec3(-std::sin(heading), 0.0f, -std::cos(heading)); // Up on the screen is -Z
        }

        // The speed that is left when an obstacle has let the tank drive forward only with the real speed.
        float LimitSpeed(float speed, float realSpeed, const TankHandling& handling)
        {
            constexpr float FreePart = 0.99f; // Less than this is a collision and not a rounding error

            const float freePart = speed != 0.0f ? std::clamp(realSpeed / speed, 0.0f, 1.0f) : 1.0f;
            if (freePart > FreePart)
                return speed;

            // Along a wall, the way forward gets shorter by the square of the cosine of the angle to the wall: once because
            // the tank slides aside, and once because this way does not lead forward. The root is the cosine itself. It does
            // not depend on the speed, so the limit is the same in every tick.
            const float limit = (speed < 0.0f ? handling.reverseSpeed : handling.maxSpeed) * std::sqrt(freePart);

            return std::clamp(speed, -limit, limit);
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

    void DriveTanks(entt::registry& registry, Physics::PhysicsWorld& physics, float seconds)
    {
        const auto tanks = registry.view<TankDrive, const World::Placement, const Physics::BodyHandle>();
        for (const auto [entity, drive, placement, body] : tanks.each())
        {
            float heading = placement.heading;
            const float wantedSpeed = TurnHull(drive, heading, seconds);
            drive.speed = ChangeSpeed(drive.speed, wantedSpeed, drive.handling, seconds);

            const float turnSpeed = Core::CalculateTurn(placement.heading, heading) / seconds;
            physics.SetMovement(body, CalculateForward(heading) * drive.speed, turnSpeed);
        }
    }

    void MoveTanks(entt::registry& registry, const Physics::PhysicsWorld& physics, float seconds)
    {
        const auto tanks = registry.view<TankDrive, World::Placement, const Physics::BodyHandle>();
        for (const auto [entity, drive, placement, body] : tanks.each())
        {
            const Physics::BodyState state = physics.GetState(body);
            const float turn = Core::CalculateTurn(placement.heading, state.heading);
            const float realSpeed = glm::dot(state.velocity, CalculateForward(state.heading));

            const float limitedSpeed = LimitSpeed(drive.speed, realSpeed, drive.handling);
            drive.lostSpeed = std::abs(drive.speed) - std::abs(limitedSpeed);
            drive.speed = limitedSpeed;
            placement.position = glm::vec3(state.position.x, placement.position.y, state.position.z);
            placement.heading = state.heading;

            if (TankTracks* tracks = registry.try_get<TankTracks>(entity); tracks != nullptr)
                RunTracks(*tracks, drive.speed * seconds, turn);
        }
    }
}
