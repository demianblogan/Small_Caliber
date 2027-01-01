#pragma once

#include "Physics/PhysicsWorld.h"

#include <glm/vec3.hpp>

#include <vector>

namespace SmallCaliber::Gameplay
{
    // What a shell of this tank flies through: the tank itself and the cover right in front of it, like sandbags or a fence.
    // So a tank fires from behind its cover, while the shells of the others hit it. Who aims at the cover itself hits it, too.
    // The axis is the one of the turret, at the height of the barrel, and the way begins there.
    [[nodiscard]] std::vector<Physics::BodyHandle> FindPassedBodies(const Physics::PhysicsWorld& physics,
                                                                    Physics::BodyHandle tank, const glm::vec3& axis,
                                                                    const glm::vec3& direction, float way);
}
