#pragma once

#include <entt/entity/registry.hpp>
#include <glm/vec3.hpp>

#include <optional>

namespace SmallCaliber::Gameplay
{
    // A component of every tank with a turret. As with TankDrive, it does not matter who gives the orders.
    struct TankTurret
    {
        // The order: the point to look at. Empty to leave the turret where it is.
        std::optional<glm::vec3> aimPoint;

        // Near the point the turret slows down: it turns by this many times the angle that is left in a second, if that is
        // less than its speed. So a hand that trembles does not shake the barrel. Empty to go on at full speed up to the
        // point.
        std::optional<float> softness;

        // Where the barrel points in the world, like World::Placement::heading. The turret keeps this direction while the hull
        // turns below it, so the aim does not run away in a bend.
        float heading = 0.0f;
        float previousHeading = 0.0f; // One tick earlier
    };

    // Turns every turret to its point for one tick, the shorter way around, at the speed from TankHandling. Called after
    // everything has moved.
    void TurnTurrets(entt::registry& registry, float seconds);

    // Where the barrel points in the picture. The factor says how much of the time between the last two ticks has passed, see
    // Core::FixedTimestep.
    [[nodiscard]] float InterpolateHeading(const TankTurret& turret, float interpolationFactor);
}
