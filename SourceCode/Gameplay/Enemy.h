#pragma once

#include "Core/Math/RandomGenerator.h"
#include "Gameplay/EnemyRanges.h"
#include "Gameplay/Level.h"
#include "Gameplay/TankDriving.h"

#include <entt/entity/registry.hpp>

#include <optional>
#include <span>

namespace SmallCaliber::Gameplay
{
    // A component of the tanks that fight against the players.
    struct Enemy
    {
        EnemyKind kind = EnemyKind::Scout;
        std::optional<EnemyRanges> ownRanges; // Instead of those of its kind
        std::optional<int> id;                // For the missions that name it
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

    // Give every enemy the numbers of its kind, unless it has its own ones. They are in the order of EnemyKind.
    void SetEnemyHandling(entt::registry& registry, std::span<const TankHandling> handlings);
    void SetEnemyRanges(entt::registry& registry, std::span<const EnemyRanges> ranges, const SenseConditions& conditions);

    // One tick for the turrets of all who are LookingAround. Who has noticed something waits until it is forgotten, but
    // who searches for the player looks around much faster. Called
    // before TurnTurrets().
    void LookAround(entt::registry& registry, float seconds, Core::RandomGenerator& random);
}
