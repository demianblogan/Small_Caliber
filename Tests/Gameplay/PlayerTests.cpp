#include "Gameplay/Player.h"
#include "Gameplay/TankGun.h"
#include "Gameplay/TankRig.h"
#include "Gameplay/TankTurret.h"
#include "World/Components.h"

#include <glm/geometric.hpp>
#include <glm/trigonometric.hpp>
#include <gtest/gtest.h>

#include <optional>

namespace SmallCaliber::Gameplay
{
    namespace
    {
        entt::entity AddPlayer(entt::registry& registry, int number, const glm::vec3& position)
        {
            const entt::entity tank = registry.create();
            registry.emplace<Player>(tank, Player{.number = number});
            registry.emplace<TankDrive>(tank);
            registry.emplace<TankGun>(tank);
            registry.emplace<TankTurret>(tank);
            registry.emplace<TankRig>(tank).muzzleHeight = 1.5f;
            registry.emplace<World::Placement>(tank, World::Placement{.position = position});

            return tank;
        }
    }

    TEST(PlayerTests, ControlsReachOnlyTheTankOfTheirPlayer)
    {
        entt::registry registry;
        const entt::entity first = AddPlayer(registry, 0, glm::vec3(0.0f));
        const entt::entity second = AddPlayer(registry, 1, glm::vec3(0.0f));

        ApplyControls(registry, 1, Input::TankControls{.moveDirection = glm::vec2(1.0f, 0.0f), .isFiring = true});

        EXPECT_EQ(registry.get<TankDrive>(first).moveDirection, glm::vec2(0.0f));
        EXPECT_EQ(registry.get<TankDrive>(second).moveDirection, glm::vec2(1.0f, 0.0f));
        EXPECT_FALSE(registry.get<TankGun>(first).isFiring);
        EXPECT_TRUE(registry.get<TankGun>(second).isFiring);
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

    TEST(PlayerTests, MouseAimsAtAPlaceOfThePicture)
    {
        entt::registry registry;
        const entt::entity tank = AddPlayer(registry, 0, glm::vec3(5.0f, 0.0f, 0.0f));
        ApplyControls(registry, 0, Input::TankControls{.aimPlace = glm::vec2(0.0f)});

        // The camera looks at this point, so it is in the middle of the picture.
        const Renderer::Camera camera{.position = glm::vec3(0.0f, 30.0f, 20.0f), .target = glm::vec3(0.0f, 1.5f, -3.0f)};
        AimTurrets(registry, camera, 1.5f);

        const std::optional<glm::vec3> point = registry.get<TankTurret>(tank).aimPoint;
        ASSERT_TRUE(point.has_value());
        EXPECT_NEAR(glm::distance(*point, camera.target), 0.0f, 1e-3f);
    }

    TEST(PlayerTests, StickAimsFromTheTank)
    {
        entt::registry registry;
        const glm::vec3 position(5.0f, 0.0f, 7.0f);
        const entt::entity tank = AddPlayer(registry, 0, position);
        const auto findWay = [&]
        {
            const glm::vec3 point = FindAimPoint(registry, tank, Renderer::Camera{}, 1.5f, 1.0f);
            EXPECT_NEAR(point.y, 1.5f, 1e-4f);

            return glm::vec2(point.x - position.x, point.z - position.z);
        };

        // Up on the screen is -Z. How far the stick is moved does not matter.
        ApplyControls(registry, 0, Input::TankControls{.aimDirection = glm::vec2(0.0f, 0.2f)});
        const glm::vec2 wayUp = findWay();
        EXPECT_NEAR(wayUp.x, 0.0f, 1e-4f);
        EXPECT_LT(wayUp.y, -1.0f);

        // The stick is let go.
        ApplyControls(registry, 0, Input::TankControls{});
        EXPECT_EQ(findWay(), wayUp);

        ApplyControls(registry, 0, Input::TankControls{.aimDirection = glm::vec2(1.0f, 0.0f)});
        EXPECT_NEAR(findWay().x, glm::length(wayUp), 1e-4f);
    }

    TEST(PlayerTests, NearCameraBringsTheAimOfTheStickAlong)
    {
        entt::registry registry;
        const entt::entity tank = AddPlayer(registry, 0, glm::vec3(0.0f));
        const auto findDistance = [&](float height)
        {
            const Renderer::Camera camera{.position = glm::vec3(0.0f, height, 0.0f), .target = glm::vec3(0.0f)};

            return -FindAimPoint(registry, tank, camera, 1.5f, 1.0f).z;
        };

        EXPECT_FLOAT_EQ(findDistance(80.0f), 10.0f);
        EXPECT_FLOAT_EQ(findDistance(40.0f), 10.0f);
        EXPECT_FLOAT_EQ(findDistance(20.0f), 5.0f);
    }

    TEST(PlayerTests, AimStaysAtTheBarrelWhenTheGamepadTakesOver)
    {
        entt::registry registry;
        const entt::entity tank = AddPlayer(registry, 0, glm::vec3(0.0f));
        registry.get<TankTurret>(tank).heading = glm::radians(90.0f); // To the left

        ApplyControls(registry, 0, Input::TankControls{.aimPlace = glm::vec2(0.5f)});
        ApplyControls(registry, 0, Input::TankControls{.moveDirection = glm::vec2(1.0f, 0.0f)});

        const glm::vec2 direction = registry.get<Player>(tank).aimDirection;
        EXPECT_NEAR(glm::distance(direction, glm::vec2(-1.0f, 0.0f)), 0.0f, 1e-4f);
    }
}
