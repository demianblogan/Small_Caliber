#pragma once

#include "Physics/PhysicsWorld.h"

#include <entt/entity/registry.hpp>
#include <glm/trigonometric.hpp>
#include <glm/vec2.hpp>

#include <optional>

namespace SmallCaliber::Gameplay
{
    // How a tank drives and fires. Every kind of tank has its own numbers. The game takes them from a file, see TankBalance.
    struct TankHandling
    {
        float maxSpeed = 8.0f;                  // In meters per second
        float reverseSpeed = 5.5f;              // The same for driving backwards
        float acceleration = 14.0f;             // In meters per second, gained in each second
        float braking = 22.0f;                  // The same for slowing down
        float turnSpeed = glm::radians(160.0f); // Of the hull, in radians per second
        float turretTurnSpeed = glm::radians(360.0f);

        float reloadTime = 1.0f;  // From one shot to the next, in seconds
        float shellSpeed = 40.0f; // In meters per second
        float shellRange = 20.0f; // In meters, see FlyingShells

        // How the hull sways on its springs. This is only seen, see HullSway.
        float pitchSway = 1.0f;     // At the start and when braking: 0 is not at all, 2 twice as far as usual
        float rollSway = 1.0f;      // The same for turns
        float swayFrequency = 1.5f; // How often the hull would swing in a second
        float swayDamping = 0.45f;  // Near 0 it swings for a long time, at 1 it comes back without swinging

        [[nodiscard]] bool operator==(const TankHandling&) const = default;
    };

    // A component of everything that drives on tracks. It does not matter who gives the orders: a player or, later, an enemy
    // that decides for itself.
    struct TankDrive
    {
        TankHandling handling;

        // The order: where to drive on the screen, +X is right, +Y is up. The length is 1, or 0 to stop. A stick of a gamepad
        // gives lengths between them, for driving slowly.
        glm::vec2 moveDirection{0.0f};

        // Where the front has to point, see World::Placement. The tank turns there on the spot, or while it drives: then it
        // goes forward or back along its hull, whatever brings it to the ordered side. Empty: the hull follows the direction.
        std::optional<float> orderedHeading;

        // In meters per second, negative when the tank drives backwards.
        float speed = 0.0f;

        // How much of the speed an obstacle has taken away in the last tick, never negative.
        float lostSpeed = 0.0f;

        // How much of its speed the ground leaves to the tank: 1 where it is dry, less in water.
        float groundSpeedShare = 1.0f;

        // The same for the damage: 1 if the tank is whole, less if it is hurt badly, see TankDamage.
        float damageSpeedShare = 1.0f;

        // The tank follows the order with its rear in front, see DriveTanks().
        bool isReversing = false;
    };

    // Orders every tank with a Physics::BodyHandle how to move in the next step of the physics.
    //
    // The hull turns to the ordered direction at its own speed and drives only where it points. The farther it still has to
    // turn, the slower it drives. A small turn therefore becomes an arc, and before a sharp one the tank brakes hard.
    //
    // If the order points behind the tank, it drives backwards at once instead of turning around: a player who has looked
    // around a corner can hide again. An order to the side brings the front forward again.
    void DriveTanks(entt::registry& registry, Physics::PhysicsWorld& physics, float seconds);

    // Called after the step of the physics: brings every tank to where it has got, and runs its TankTracks if it has them.
    //
    // A tank that drives into an obstacle slides along it. The more directly it drives into it, the slower it gets, so it can
    // drive away at once and does not jump forward at the end of a wall.
    void MoveTanks(entt::registry& registry, const Physics::PhysicsWorld& physics, float seconds);
}
