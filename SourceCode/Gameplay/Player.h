#pragma once

#include "Gameplay/TankDriving.h"
#include "Input/TankControls.h"
#include "Renderer/Camera.h"

#include <entt/entity/registry.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

#include <optional>

namespace SmallCaliber::Gameplay
{
    // A component of the tanks that people drive.
    struct Player
    {
        int number = 0; // The first player is 0

        // Where the player aims: at this place of the picture, or, if it is empty, in this direction from the tank, on the
        // screen and with the length 1. See Input::TankControls.
        std::optional<glm::vec2> aimPlace;
        glm::vec2 aimDirection{0.0f, 1.0f};
    };

    // Gives the orders of a player to their tank. The aim of a stick that is let go stays: after the mouse, it is where the
    // barrel points.
    void ApplyControls(entt::registry& registry, int playerNumber, const Input::TankControls& controls);

    // The point of the world that the player of this tank aims at, at the height of the barrel. The camera is the one that the
    // player sees. The factor says how much of the time between the last two ticks has passed, see Core::FixedTimestep.
    [[nodiscard]] glm::vec3 FindAimPoint(const entt::registry& registry, entt::entity tank, const Renderer::Camera& camera,
                                         float aspectRatio, float interpolationFactor);

    // Tells the turrets of all players which point to look at.
    void AimTurrets(entt::registry& registry, const Renderer::Camera& camera, float aspectRatio);

    // Gives the tanks of all players these numbers.
    void SetPlayerHandling(entt::registry& registry, const TankHandling& handling);

    // The point in the middle between all players, which the camera follows. Without players, the middle of the level.
    [[nodiscard]] glm::vec3 FindMiddleOfPlayers(const entt::registry& registry);
}
