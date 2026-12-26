#include "Gameplay/Player.h"

#include "Gameplay/TankTurret.h"
#include "World/Components.h"

namespace SmallCaliber::Gameplay
{
    void ApplyControls(entt::registry& registry, int playerNumber, const Input::TankControls& controls)
    {
        for (const auto [entity, player, drive] : registry.view<const Player, TankDrive>().each())
            if (player.number == playerNumber)
                drive.moveDirection = controls.moveDirection;
    }

    void AimTurret(entt::registry& registry, int playerNumber, const glm::vec3& point)
    {
        for (const auto [entity, player, turret] : registry.view<const Player, TankTurret>().each())
            if (player.number == playerNumber)
                turret.aimPoint = point;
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
