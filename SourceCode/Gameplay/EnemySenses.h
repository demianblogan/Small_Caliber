#pragma once

#include "Gameplay/EnemyRanges.h"
#include "Gameplay/FlyingShells.h"
#include "Physics/PhysicsWorld.h"

#include <entt/entity/registry.hpp>
#include <glm/vec3.hpp>

#include <optional>

namespace SmallCaliber::Gameplay
{
    // A component of every enemy: what the crew knows of the players.
    struct EnemySenses
    {
        EnemyRanges ranges;

        bool isPlayerNoticed = false; // In this tick
        bool isPlayerKnown = false;   // Noticed or felt, and not forgotten yet. A noise alone is not enough

        // Where the player is or was noticed last, or where a noise was heard. The crew looks there and forgets the place
        // after a while.
        std::optional<glm::vec3> suspiciousPlace;
        float attentionLeft = 0.0f; // In seconds

        // The tank is at this place, and nobody is there: the turret quickly looks around, see LookAround().
        bool isSearching = false;
    };

    // One tick: all enemies look for the players and listen to their engines. A turret turns to the suspicious place. Called
    // after LookAround() and before TurnTurrets().
    void NoticePlayers(entt::registry& registry, const Physics::PhysicsWorld& physics, float seconds);

    // A player has fired at this place. Who already notices a player pays no attention to it.
    void HearShot(entt::registry& registry, const glm::vec3& place);

    // A shell has exploded. If a player has fired it from so far away that the shot itself was not heard, the crew looks to
    // the explosion. Who knows where the player is pays no attention to it.
    void HearExplosion(entt::registry& registry, const ShellHit& hit);

    // A shell has hit something. If it was an enemy and a player has fired, the crew knows at once where this player is, no
    // matter how far away.
    void FeelHit(entt::registry& registry, const ShellHit& hit);

    // No player is left, so nobody looks for one any more: the enemies go back to their posts and routes.
    void ForgetPlayers(entt::registry& registry);
}
