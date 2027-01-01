#pragma once

#include "Physics/PhysicsWorld.h"
#include "Renderer/Camera.h"

#include <entt/entity/registry.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

namespace SmallCaliber::Gameplay
{
    // A component of every enemy: the crew at the gun.
    struct EnemyGunner
    {
        // How long the crew has had a player before its eyes, in seconds. It begins again when the player is forgotten, so a
        // player who disappears behind a tree for a moment does not confuse anybody.
        float timeWithPlayer = 0.0f;

        // Whether the player knows of this enemy or has begun the fight, see LetSeenEnemiesFire().
        bool mayFire = false;
    };

    // Whether a shell from this place gets to the target: no high obstacle and no other enemy is in its way or close to it.
    // Also not behind the target, where a shell that misses flies on.
    [[nodiscard]] bool IsFireLineFree(const entt::registry& registry, const Physics::PhysicsWorld& physics,
                                      entt::entity shooter, glm::vec2 place, glm::vec2 target);

    // A player cannot see danger that is outside the picture, so the Scouts do not fire the first shot from there. They hunt
    // the player nevertheless. As soon as they come into the picture or the player fires, they may fire, and it stays so
    // until they have forgotten the player. Other kinds do not care: an artillery tank is meant to fire from far away.
    //
    // The camera is the one with the widest view, so that coming nearer is no advantage. Called in every tick before
    // OrderEnemyFire().
    void LetSeenEnemiesFire(entt::registry& registry, const Renderer::Camera& camera, float aspectRatio);

    // The same for all who hear a shot of the player at this place. Called after HearShot().
    void LetEnemiesFireBack(entt::registry& registry, const glm::vec3& place);

    // One tick: gives the guns of the enemies their orders. Who notices a player needs a moment to understand it, and then
    // fires as soon as the turret points there, again and again. It aims at the place where the player is now, so who keeps
    // moving is hard to hit. Nobody fires if a rock or another enemy is in the way. Called after TurnTurrets() and before
    // FireGuns().
    void OrderEnemyFire(entt::registry& registry, const Physics::PhysicsWorld& physics, float seconds);
}
