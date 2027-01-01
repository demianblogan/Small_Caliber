#pragma once

#include "Gameplay/DrivingMap.h"
#include "Physics/PhysicsWorld.h"

#include <entt/entity/registry.hpp>
#include <glm/vec2.hpp>

#include <limits>

namespace SmallCaliber::Gameplay
{
    // A component: the enemy knows of a player and fights. Until then its usual orders have to wait.
    struct Chasing
    {
        glm::vec2 goal{std::numeric_limits<float>::max()}; // The last one that it got
        float timeSinceOrder = 0.0f;                       // In seconds
        bool isGoingAside = false;                         // To a place from which no friend is in the way
        bool isBackingOff = false;                         // The player is too near
    };

    // One tick: who knows of a player drives up to it until the gun can reach it, stops there and fires. It drives on if the
    // player gets away, hides or stands behind another enemy, and backs off if the player comes very near. Nobody drives to a
    // place farther from its post than the pursuit radius. Who has forgotten the player goes back to its route or its place.
    // Called before FollowRoutes() and SteerAlongWays().
    void ChasePlayers(entt::registry& registry, const Physics::PhysicsWorld& physics, const DrivingMap& map, float seconds);
}
