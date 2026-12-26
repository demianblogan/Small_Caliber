#pragma once

#include "Gameplay/TankDriving.h"
#include "Input/TankControls.h"

#include <entt/entity/registry.hpp>
#include <glm/vec3.hpp>

namespace SmallCaliber::Gameplay
{
    // A component of the tanks that people drive.
    struct Player
    {
        int number = 0; // The first player is 0
    };

    // Gives the orders of a player to their tank.
    void ApplyControls(entt::registry& registry, int playerNumber, const Input::TankControls& controls);

    // Tells the turret of a player's tank which point of the world to look at.
    void AimTurret(entt::registry& registry, int playerNumber, const glm::vec3& point);

    // Gives the tanks of all players these numbers.
    void SetPlayerHandling(entt::registry& registry, const TankHandling& handling);

    // The point in the middle between all players, which the camera follows. Without players, the middle of the level.
    [[nodiscard]] glm::vec3 FindMiddleOfPlayers(const entt::registry& registry);
}
