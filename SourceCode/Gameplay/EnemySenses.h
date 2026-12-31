#pragma once

#include "Physics/PhysicsWorld.h"

#include <entt/entity/registry.hpp>
#include <glm/trigonometric.hpp>
#include <glm/vec3.hpp>

#include <optional>

namespace SmallCaliber::Gameplay
{
    // How far an enemy notices something, in meters. Every kind has its own numbers, see TankBalance.
    struct SenseRanges
    {
        // The crew sees the player in front of the barrel, in a sector with this angle, if nothing high is between them.
        float sightRadius = 18.0f;
        float sightAngle = glm::radians(100.0f);

        // All around, the crew hears the engine of the player, also through a wall.
        float engineRadius = 6.0f;

        // And from here it hears a shot.
        float shotRadius = 25.0f;

        [[nodiscard]] bool operator==(const SenseRanges&) const = default;
    };

    // A component of every enemy: what the crew knows of the players.
    struct EnemySenses
    {
        SenseRanges ranges;

        bool isPlayerNoticed = false; // In this tick

        // Where the player is or was noticed last, or where a shot was heard. The crew looks there and forgets the place after
        // a while.
        std::optional<glm::vec3> suspiciousPlace;
        float attentionLeft = 0.0f; // In seconds
    };

    // One tick: all enemies look for the players and listen to their engines. A turret turns to the suspicious place. Called
    // after LookAround() and before TurnTurrets().
    void NoticePlayers(entt::registry& registry, const Physics::PhysicsWorld& physics, float seconds);

    // A player has fired at this place. Who already notices a player pays no attention to it.
    void HearShot(entt::registry& registry, const glm::vec3& place);
}
