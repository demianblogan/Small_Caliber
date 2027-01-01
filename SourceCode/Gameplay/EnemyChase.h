#pragma once

#include "Gameplay/DrivingMap.h"
#include "Physics/PhysicsWorld.h"

#include <entt/entity/registry.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

#include <limits>

namespace SmallCaliber::Gameplay
{
    // A component: the enemy fights against a player, looks for one or looks after a noise. Its usual orders have to wait.
    struct Chasing
    {
        glm::vec2 goal{std::numeric_limits<float>::max()}; // The last one that it got
        float timeSinceOrder = 0.0f;                       // In seconds
        bool isGoingAside = false;                         // To a place from which no friend is in the way
        bool isBackingOff = false;                         // The player is too near

        // The place where the player or a noise was, and for how long there is nothing new, in seconds.
        glm::vec3 lastPlace{0.0f};
        float timeWithoutNews = 0.0f;
    };

    // A component: a tank that stands on its post is on the way back to it, and then turns to where it has looked before.
    struct TurningBack
    {
        float heading = 0.0f;
    };

    // One tick: who knows of a player drives up to it until the gun can reach it, stops there and fires. It drives on if the
    // player gets away, hides or stands behind another enemy, and backs off if the player comes very near. Nobody drives to a
    // place farther from its post than the pursuit radius.
    //
    // Who has lost the player drives to the place where it was seen last, and looks around there for some seconds. After a
    // noise, a tank that stands does the same, but only inside the post radius. Patrols go on and only turn their turrets.
    // Who finds nobody goes back to its route or its place.
    //
    // Called before FollowRoutes() and SteerAlongWays().
    void ChasePlayers(entt::registry& registry, const Physics::PhysicsWorld& physics, const DrivingMap& map, float seconds);
}
