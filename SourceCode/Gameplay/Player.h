#pragma once

#include "Gameplay/TankDriving.h"
#include "Input/TankControls.h"
#include "Physics/PhysicsWorld.h"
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

        float stickTilt = 0.0f; // Of the stick that aims, from 0 to 1

        bool isAimAssisted = false; // Only with a stick, see AssistAim()
    };

    // To which side of the screen the camera moves so that the player sees more of what they aim at: +X is right, +Y is up,
    // from -1 to 1. Zero as long as the mouse is around the middle of the picture or the stick is let go. Also if there are
    // two players: they share the picture.
    [[nodiscard]] glm::vec2 FindLook(const entt::registry& registry);

    // What a player aims at. The mouse shows the place to which the turret turns. A stick turns the turret itself, and the aim
    // is where the barrel points.
    struct PlayerAim
    {
        glm::vec3 point{0.0f};
        float shellWay = 0.0f; // From the axis of the turret: there the shell reaches the ground if it hits nothing
    };

    // Gives the orders of a player to their tank. The aim of a stick that is let go stays: after the mouse, it is where the
    // barrel points.
    void ApplyControls(entt::registry& registry, int playerNumber, const Input::TankControls& controls);

    // What the player of this tank aims at: a place on the ground, or a thing at the height of the barrel. It is not nearer
    // than 4 m and not farther than the range of the shell; with a stick it is always as far away as possible, but in the
    // picture. Right behind a barrier it is the barrier itself, unless an enemy is there, too: otherwise the shells would fly
    // over what the player has to destroy. An aim shortly before a tank goes on to its hull, but never changes its direction.
    // The camera is the one that the player sees. The factor says how much of the time between the last two ticks has passed,
    // see Core::FixedTimestep.
    [[nodiscard]] PlayerAim FindAim(const entt::registry& registry, const Physics::PhysicsWorld& physics, entt::entity tank,
                                    const Renderer::Camera& camera, float aspectRatio, float interpolationFactor);

    // Tells the turrets of all players which point to look at, and their guns how far to fire.
    void AimTurrets(entt::registry& registry, const Physics::PhysicsWorld& physics, const Renderer::Camera& camera,
                    float aspectRatio);

    // Turns the help of AssistAim() on or off for all players.
    void SetAimAssist(entt::registry& registry, bool isOn);

    // Gives the tanks of all players these numbers.
    void SetPlayerHandling(entt::registry& registry, const TankHandling& handling);

    // The point in the middle between all players, which the camera follows. Without players, the middle of the level.
    [[nodiscard]] glm::vec3 FindMiddleOfPlayers(const entt::registry& registry);
}
