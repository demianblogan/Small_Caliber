#include "Gameplay/Player.h"
#include "Gameplay/TankDriving.h"
#include "World/Components.h"

#include <gtest/gtest.h>

namespace SmallCaliber::Gameplay
{
    namespace
    {
        entt::entity AddPlayer(entt::registry& registry, int number, const glm::vec3& position)
        {
            const entt::entity tank = registry.create();
            registry.emplace<Player>(tank, Player{.number = number});
            registry.emplace<TankDrive>(tank);
            registry.emplace<World::Placement>(tank, World::Placement{.position = position});

            return tank;
        }
    }

    TEST(PlayerTests, ControlsReachOnlyTheTankOfTheirPlayer)
    {
        entt::registry registry;
        const entt::entity first = AddPlayer(registry, 0, glm::vec3(0.0f));
        const entt::entity second = AddPlayer(registry, 1, glm::vec3(0.0f));

        ApplyControls(registry, 1, Input::TankControls{.moveDirection = glm::vec2(1.0f, 0.0f)});

        EXPECT_EQ(registry.get<TankDrive>(first).moveDirection, glm::vec2(0.0f));
        EXPECT_EQ(registry.get<TankDrive>(second).moveDirection, glm::vec2(1.0f, 0.0f));
    }

    TEST(PlayerTests, MiddleIsBetweenAllPlayers)
    {
        entt::registry registry;
        EXPECT_EQ(FindMiddleOfPlayers(registry), glm::vec3(0.0f));

        AddPlayer(registry, 0, glm::vec3(4.0f, 0.0f, 2.0f));
        EXPECT_EQ(FindMiddleOfPlayers(registry), glm::vec3(4.0f, 0.0f, 2.0f));

        AddPlayer(registry, 1, glm::vec3(-2.0f, 0.0f, 6.0f));
        EXPECT_EQ(FindMiddleOfPlayers(registry), glm::vec3(1.0f, 0.0f, 4.0f));
    }
}
