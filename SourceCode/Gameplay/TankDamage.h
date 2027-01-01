#pragma once

#include "Core/Math/RandomGenerator.h"
#include "Gameplay/FlyingShells.h"
#include "Gameplay/Level.h"

#include <entt/entity/registry.hpp>

namespace SmallCaliber::Gameplay
{
    // What a shell of the player takes away.
    inline constexpr float ShellDamage = 10.0f;

    // A component of every tank that can be destroyed.
    struct TankDamage
    {
        float health = 20.0f;

        // With so much health or less it drives only slowly.
        float slowHealth = 10.0f;
        bool isAntennaBent = false;
    };

    [[nodiscard]] float GetFullHealth(EnemyKind kind);

    // Enemies become slow at a half of their health.
    [[nodiscard]] TankDamage CreateTankDamage(EnemyKind kind);

    // A shell of a player hits a tank: it leaves a mark where it has hit, and the tank loses health. After the first hit some
    // parts fly off, and the hole burns for a moment and smokes. Nothing happens if the shell has hit something else or comes
    // from another enemy. The tanks must be posed. Returns the tank if it is destroyed now, otherwise null.
    [[nodiscard]] entt::entity DamageTank(entt::registry& registry, const ShellHit& hit, Core::RandomGenerator& random);

    // Shows what is bent. Called after the tanks were posed.
    void PoseDamage(entt::registry& registry);
}
