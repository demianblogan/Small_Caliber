#include "Gameplay/TankDriving.h"

#include "Core/Math/Angle.h"
#include "World/Components.h"

#include <glm/common.hpp>
#include <glm/geometric.hpp>
#include <glm/vec3.hpp>

#include <algorithm>
#include <cmath>

namespace SmallCaliber::Gameplay
{
    namespace
    {
        // Brings a value closer to another one, but not past it.
        float Approach(float value, float goal, float maxStep)
        {
            return value + std::clamp(goal - value, -maxStep, maxStep);
        }

        // Turns the hull and returns the speed that suits the rest of the turn.
        float TurnHull(const TankDrive& drive, float& heading, float seconds)
        {
            const float orderedPart = std::min(glm::length(drive.moveDirection), 1.0f);
            if (orderedPart == 0.0f)
                return 0.0f;

            // The heading is 0 when the tank points up on the screen and grows counter-clockwise.
            const float orderedHeading = std::atan2(-drive.moveDirection.x, drive.moveDirection.y);
            const float maxTurn = drive.handling.turnSpeed * seconds;
            heading += std::clamp(Core::CalculateTurn(heading, orderedHeading), -maxTurn, maxTurn);
            heading = Core::CalculateTurn(0.0f, heading); // Without full turns, or the number would grow forever

            // 1 when the tank points to where it has to go, 0 from a quarter turn on. Squared, it slows down earlier.
            const float alignment = std::max(std::cos(Core::CalculateTurn(heading, orderedHeading)), 0.0f);

            return drive.handling.maxSpeed * orderedPart * alignment * alignment;
        }
    }

    void DriveTanks(entt::registry& registry, World::LevelSize levelSize, float seconds)
    {
        // TODO(Physics): the collisions stop a tank at the edge of the level. Until then, its middle stays this far away.
        constexpr float EdgeDistance = 2.0f;
        const glm::vec3 farthest(levelSize.width * 0.5f - EdgeDistance, 0.0f, levelSize.depth * 0.5f - EdgeDistance);

        for (const auto [entity, drive, placement] : registry.view<TankDrive, World::Placement>().each())
        {
            const float wantedSpeed = TurnHull(drive, placement.heading, seconds);
            const float change = wantedSpeed > drive.speed ? drive.handling.acceleration : drive.handling.braking;
            drive.speed = Approach(drive.speed, wantedSpeed, change * seconds);

            // Up on the screen is -Z.
            const glm::vec3 forward(-std::sin(placement.heading), 0.0f, -std::cos(placement.heading));
            placement.position = glm::clamp(placement.position + forward * (drive.speed * seconds), -farthest, farthest);
        }
    }
}
