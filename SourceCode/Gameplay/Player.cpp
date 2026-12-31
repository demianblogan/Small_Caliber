#include "Gameplay/Player.h"

#include "Gameplay/TankGun.h"
#include "Gameplay/TankRig.h"
#include "Gameplay/TankTurret.h"
#include "World/Components.h"
#include "World/SceneObjects.h"

#include <glm/geometric.hpp>

#include <algorithm>
#include <cmath>

namespace SmallCaliber::Gameplay
{
    void ApplyControls(entt::registry& registry, int playerNumber, const Input::TankControls& controls)
    {
        for (const auto [entity, player, drive, gun, turret] :
             registry.view<Player, TankDrive, TankGun, const TankTurret>().each())
        {
            if (player.number != playerNumber)
                continue;

            drive.moveDirection = controls.moveDirection;
            gun.isFiring = controls.isFiring;

            // The heading is 0 when the barrel points up on the screen and grows counter-clockwise.
            if (glm::length(controls.aimDirection) > 0.0f)
                player.aimDirection = glm::normalize(controls.aimDirection);
            else if (player.aimPlace.has_value())
                player.aimDirection = glm::vec2(-std::sin(turret.heading), std::cos(turret.heading));
            player.aimPlace = controls.aimPlace;
        }
    }

    glm::vec3 FindAimPoint(const entt::registry& registry, entt::entity tank, const Renderer::Camera& camera,
                           float aspectRatio, float interpolationFactor)
    {
        // Shells fly at the height of the barrel. The player aims at a point there and not on the ground, or the shell would
        // miss what is seen under the aim.
        const float height = registry.get<TankRig>(tank).muzzleHeight;
        const Player& player = registry.get<Player>(tank);
        if (player.aimPlace.has_value())
            return Renderer::FindPointAtHeight(camera, aspectRatio, *player.aimPlace, height);

        // Always at the same distance: a stick that is let go passes all shorter ways, and the aim would jump to the tank.
        // Only a camera that has come nearer brings the aim along, or it would be outside of the picture. Up on the screen is
        // -Z.
        constexpr float LongestDistance = 10.0f;
        constexpr float ShareOfView = 0.25f; // Of the way from the camera to what it looks at
        const float distance = std::min(LongestDistance, glm::distance(camera.position, camera.target) * ShareOfView);
        const glm::vec3 position = World::InterpolatePlacement(registry, tank, interpolationFactor).position;

        return position + glm::vec3(player.aimDirection.x * distance, height, -player.aimDirection.y * distance);
    }

    void AimTurrets(entt::registry& registry, const Renderer::Camera& camera, float aspectRatio)
    {
        for (const entt::entity tank : registry.view<const Player, const TankRig, const World::Placement, TankTurret>())
            registry.get<TankTurret>(tank).aimPoint = FindAimPoint(registry, tank, camera, aspectRatio, 1.0f);
    }

    void SetPlayerHandling(entt::registry& registry, const TankHandling& handling)
    {
        for (const auto [entity, player, drive] : registry.view<const Player, TankDrive>().each())
            drive.handling = handling;
    }

    glm::vec3 FindMiddleOfPlayers(const entt::registry& registry)
    {
        glm::vec3 sum(0.0f);
        int count = 0;
        for (const auto [entity, player, placement] : registry.view<const Player, const World::Placement>().each())
        {
            sum += placement.position;
            ++count;
        }

        return count > 0 ? sum / static_cast<float>(count) : sum;
    }
}
