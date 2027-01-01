#pragma once

#include "Physics/PhysicsWorld.h"

#include <entt/entity/registry.hpp>
#include <glm/vec3.hpp>

namespace SmallCaliber::Gameplay
{
    // Helps a player who aims with a stick: near an enemy the aim moves more slowly and towards it, so a small mistake of the
    // thumb is no miss. It does not aim ahead of an enemy that drives: that is the task of the player. But it does not disturb
    // it either: between the enemy and the place where a shell would meet it, the aim follows the stick.
    //
    // Returns the direction, with the length 1, that belongs to the one of the stick. It depends on nothing that was before,
    // so the aim never moves by itself while the stick and the tanks stand still, and the player can always leave the enemy.
    // Enemies behind something high or farther away than the longest way, in meters, do not count.
    [[nodiscard]] glm::vec3 AssistAim(const entt::registry& registry, const Physics::PhysicsWorld& physics, entt::entity tank,
                                      const glm::vec3& direction, float longestWay);

    // Whether somebody who fires in this direction may mean an enemy. The same enemies count as above.
    [[nodiscard]] bool IsEnemyAhead(const entt::registry& registry, const Physics::PhysicsWorld& physics, entt::entity tank,
                                    const glm::vec3& direction, float longestWay);
}
