#pragma once

#include "Core/Math/RandomGenerator.h"
#include "Gameplay/Level.h"
#include "Gameplay/TankDriving.h"

#include <entt/entity/registry.hpp>

#include <span>

namespace SmallCaliber::Gameplay
{
    // A component of the tanks that fight against the players.
    struct Enemy
    {
        EnemyKind kind = EnemyKind::Scout;
    };

    // A component: the crew has nothing to do and looks around. The turret rests for some seconds, turns calmly to another
    // side, rests again and so on. The angles are counted from the front of the hull, in radians and counter-clockwise.
    struct LookingAround
    {
        float from = 0.0f;
        float to = 0.0f;
        float time = 0.0f; // Since the last rest began, in seconds
        float restDuration = 0.0f;
        float turnDuration = 0.0f;
    };

    // Gives every enemy the numbers of its kind. They are in the order of EnemyKind.
    void SetEnemyHandling(entt::registry& registry, std::span<const TankHandling> handlings);

    // One tick for the turrets of all who are LookingAround. Called before TurnTurrets().
    void LookAround(entt::registry& registry, float seconds, Core::RandomGenerator& random);
}
