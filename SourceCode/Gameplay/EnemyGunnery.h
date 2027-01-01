#pragma once

#include "Physics/PhysicsWorld.h"

#include <entt/entity/registry.hpp>
#include <glm/vec2.hpp>

namespace SmallCaliber::Gameplay
{
    // A component of every enemy: the crew at the gun.
    struct EnemyGunner
    {
        // How long the crew has had a player before its eyes, in seconds. It begins again when the player is forgotten, so a
        // player who disappears behind a tree for a moment does not confuse anybody.
        float timeWithPlayer = 0.0f;
    };

    // Whether a shell from this place gets to the target: no high obstacle and no other enemy is in its way or close to it.
    // Also not behind the target, where a shell that misses flies on.
    [[nodiscard]] bool IsFireLineFree(const entt::registry& registry, const Physics::PhysicsWorld& physics,
                                      entt::entity shooter, glm::vec2 place, glm::vec2 target);

    // One tick: gives the guns of the enemies their orders. Who notices a player needs a moment to understand it, and then
    // fires as soon as the turret points there, again and again. It aims at the place where the player is now, so who keeps
    // moving is hard to hit. Nobody fires if a rock or another enemy is in the way. Called after TurnTurrets() and before
    // FireGuns().
    void OrderEnemyFire(entt::registry& registry, const Physics::PhysicsWorld& physics, float seconds);
}
