#include "Gameplay/TankTurret.h"

#include "Core/Math/Angle.h"
#include "Gameplay/TankDriving.h"
#include "World/Components.h"

#include <glm/geometric.hpp>
#include <glm/vec2.hpp>

#include <algorithm>
#include <cmath>

namespace SmallCaliber::Gameplay
{
    void TurnTurrets(entt::registry& registry, float seconds)
    {
        // A point right above the axis of the turret has no direction, and next to it the smallest movement of the mouse would
        // spin the turret.
        constexpr float MinDistance = 0.3f;

        for (const auto [entity, turret, drive, placement] :
             registry.view<TankTurret, const TankDrive, const World::Placement>().each())
        {
            turret.previousHeading = turret.heading;
            if (!turret.aimPoint.has_value())
                continue;

            const glm::vec2 way(turret.aimPoint->x - placement.position.x, turret.aimPoint->z - placement.position.z);
            if (glm::length(way) < MinDistance)
                continue;

            // The heading is 0 when the barrel points to -Z and grows counter-clockwise.
            const float turn = Core::CalculateTurn(turret.heading, std::atan2(-way.x, -way.y));
            float speed = drive.handling.turretTurnSpeed;
            if (turret.softness.has_value())
                speed = std::min(speed, std::abs(turn) * *turret.softness);
            const float maxTurn = speed * seconds;
            turret.heading = Core::CalculateTurn(0.0f, turret.heading + std::clamp(turn, -maxTurn, maxTurn));
        }
    }

    float InterpolateHeading(const TankTurret& turret, float interpolationFactor)
    {
        return turret.previousHeading + Core::CalculateTurn(turret.previousHeading, turret.heading) * interpolationFactor;
    }
}
