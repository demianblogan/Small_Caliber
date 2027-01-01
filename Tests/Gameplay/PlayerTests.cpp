#include "Gameplay/Breakables.h"
#include "Gameplay/Enemy.h"
#include "Gameplay/Player.h"
#include "Gameplay/Solid.h"
#include "Gameplay/TankGun.h"
#include "Gameplay/TankRig.h"
#include "Gameplay/TankTurret.h"
#include "World/Components.h"

#include <glm/geometric.hpp>
#include <glm/trigonometric.hpp>
#include <glm/vec4.hpp>
#include <gtest/gtest.h>

#include <cmath>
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

    class PlayerAimTests : public testing::Test
    {
    protected:
        // The mouse is in the middle of the picture, and the camera looks at this place.
        void LookAt(const glm::vec3& target)
        {
            m_camera = Renderer::Camera{.position = target + glm::vec3(0.0f, 60.0f, 35.0f), .target = target};
            ApplyControls(m_registry, 0, Input::TankControls{.aimPlace = glm::vec2(0.0f)});
        }

        // And waits until the turret has followed.
        void MoveStick(const glm::vec2& stick, float seconds = 2.0f)
        {
            constexpr float TickTime = 1.0f / 60.0f;

            ApplyControls(m_registry, 0, Input::TankControls{.aimDirection = stick});
            for (float time = 0.0f; time < seconds; time += TickTime)
            {
                AimTurrets(m_registry, m_physics, m_camera, 1.5f);
                TurnTurrets(m_registry, TickTime);
            }
        }

        [[nodiscard]] PlayerAim Find() const
        {
            return FindAim(m_registry, m_physics, m_tank, m_camera, 1.5f, 1.0f);
        }

        void AddEnemy(const glm::vec3& position)
        {
            const entt::entity enemy = m_registry.create();
            m_registry.emplace<TankDrive>(enemy);
            m_registry.emplace<Physics::BodyHandle>(
                enemy, m_physics.AddMovingBox(Physics::Box{.position = position, .size = glm::vec2(4.0f)}));
        }

        entt::registry m_registry;
        Physics::PhysicsWorld m_physics;
        entt::entity m_tank = AddPlayer(m_registry, 0, glm::vec3(0.0f));
        Renderer::Camera m_camera{.position = glm::vec3(0.0f, 90.0f, 1.0f)};
    };

    TEST_F(PlayerAimTests, MouseAimsAtThePlaceOnTheGround)
    {
        const glm::vec3 place(6.0f, 0.0f, -8.0f);
        LookAt(place);
        AimTurrets(m_registry, m_physics, m_camera, 1.5f);

        const std::optional<glm::vec3> point = m_registry.get<TankTurret>(m_tank).aimPoint;
        ASSERT_TRUE(point.has_value());
        EXPECT_NEAR(glm::distance(*point, place), 0.0f, 1e-3f);
        EXPECT_NEAR(m_registry.get<TankGun>(m_tank).shellWay.value_or(0.0f), 10.0f, 1e-3f);
    }

    TEST_F(PlayerAimTests, MouseCannotAimTooNearOrTooFar)
    {
        LookAt(glm::vec3(1.0f, 0.0f, 0.0f));
        EXPECT_NEAR(glm::distance(Find().point, glm::vec3(4.0f, 0.0f, 0.0f)), 0.0f, 1e-3f);

        LookAt(glm::vec3(0.0f, 0.0f, 30.0f));
        EXPECT_NEAR(glm::distance(Find().point, glm::vec3(0.0f, 0.0f, 20.0f)), 0.0f, 1e-3f);

        // The barrel looks up on the screen.
        LookAt(glm::vec3(0.0f));
        EXPECT_NEAR(glm::distance(Find().point, glm::vec3(0.0f, 0.0f, -4.0f)), 0.0f, 1e-3f);
    }

    TEST_F(PlayerAimTests, MouseOnAThingAimsAtTheHeightOfTheBarrel)
    {
        m_physics.AddObstacle(Physics::Box{.position = glm::vec3(10.0f, 0.0f, 0.0f), .size = glm::vec2(1.0f)});
        LookAt(glm::vec3(10.0f, 0.0f, 0.0f));

        EXPECT_NEAR(Find().point.y, 1.5f, 1e-4f);
    }

    TEST_F(PlayerAimTests, AimGoesOnToATankShortlyBehindIt)
    {
        AddEnemy(glm::vec3(12.0f, 0.0f, 0.0f)); // Its side is 10 m away

        LookAt(glm::vec3(9.0f, 0.0f, 0.0f));
        EXPECT_NEAR(glm::distance(Find().point, glm::vec3(10.0f, 1.5f, 0.0f)), 0.0f, 0.05f);
        EXPECT_GT(Find().shellWay, 11.0f);

        LookAt(glm::vec3(7.0f, 0.0f, 0.0f));
        EXPECT_NEAR(Find().shellWay, 7.0f, 1e-3f);

        LookAt(glm::vec3(9.0f, 0.0f, 4.0f)); // Past the tank
        EXPECT_NEAR(glm::distance(Find().point, glm::vec3(9.0f, 0.0f, 4.0f)), 0.0f, 1e-3f);
    }

    TEST_F(PlayerAimTests, StickAlwaysAimsAsFarAsPossible)
    {
        // Up on the screen is -Z. How far the stick is moved does not matter.
        MoveStick(glm::vec2(0.0f, 0.2f));
        EXPECT_NEAR(glm::distance(Find().point, glm::vec3(0.0f, 0.0f, -20.0f)), 0.0f, 1e-3f);

        MoveStick(glm::vec2(1.0f, 0.0f));
        EXPECT_NEAR(glm::distance(Find().point, glm::vec3(20.0f, 0.0f, 0.0f)), 0.0f, 1e-3f);

        // The stick is let go.
        MoveStick(glm::vec2(0.0f));
        EXPECT_NEAR(glm::distance(Find().point, glm::vec3(20.0f, 0.0f, 0.0f)), 0.0f, 1e-3f);
    }

    TEST_F(PlayerAimTests, StickTurnsTheTurretAndTheAimStaysAtTheBarrel)
    {
        MoveStick(glm::vec2(1.0f, 0.0f), 0.1f);
        const float heading = m_registry.get<TankTurret>(m_tank).heading;
        EXPECT_LT(heading, glm::radians(-20.0f));
        EXPECT_GT(heading, glm::radians(-40.0f)); // 360 degrees in a second
        EXPECT_NEAR(std::atan2(-Find().point.x, -Find().point.z), heading, 1e-3f);

        // A thumb that trembles moves the barrel less than itself.
        MoveStick(glm::vec2(0.0f, 1.0f));
        MoveStick(glm::vec2(0.1f, 1.0f), 0.05f);
        EXPECT_GT(m_registry.get<TankTurret>(m_tank).heading, -0.05f);
    }

    TEST_F(PlayerAimTests, StickAimsAtTheBarrierInFrontOfTheTankUnlessAnEnemyIsBehindIt)
    {
        const entt::entity barrier = m_registry.create();
        const Physics::BodyHandle body =
            m_physics.AddObstacle(Physics::Box{.position = glm::vec3(0.0f, 0.0f, -3.5f), .size = glm::vec2(5.0f, 1.0f)},
                                  Physics::ObstacleHeight::Cover);
        m_registry.emplace<Solid>(barrier, Solid{.bodies = {body}});
        m_registry.emplace<Breakable>(barrier).breakage.hitsToBreak = 2;
        MoveStick(glm::vec2(0.0f, 1.0f));
        EXPECT_NEAR(Find().shellWay, 3.2f, 0.01f);

        const entt::entity enemy = m_registry.create();
        m_registry.emplace<Enemy>(enemy);
        m_registry.emplace<World::Placement>(enemy, World::Placement{.position = glm::vec3(0.0f, 0.0f, -12.0f)});
        EXPECT_NEAR(Find().shellWay, 20.0f, 1e-3f);
        m_registry.destroy(enemy);

        // A fence is no barrier.
        m_registry.get<Breakable>(barrier).breakage.hitsToBreak = 0;
        EXPECT_NEAR(Find().shellWay, 20.0f, 1e-3f);
    }

    TEST_F(PlayerAimTests, AimOfTheStickStaysInThePicture)
    {
        m_camera.position = glm::vec3(0.0f, 30.0f, 1.0f);
        MoveStick(glm::vec2(0.0f, 1.0f));

        const PlayerAim aim = Find();
        const glm::vec4 place = Renderer::CalculateViewProjection(m_camera, 1.5f) * glm::vec4(aim.point, 1.0f);
        EXPECT_NEAR(place.y / place.w, 0.92f, 1e-3f);
        EXPECT_LT(aim.shellWay, 10.0f);
    }

    TEST_F(PlayerAimTests, OnlyTheStickIsAssistedAndOnlyIfThePlayerWantsIt)
    {
        const entt::entity enemy = m_registry.create();
        m_registry.emplace<Enemy>(enemy);
        m_registry.emplace<TankDrive>(enemy);
        m_registry.emplace<World::Placement>(enemy, World::Placement{.position = glm::vec3(0.0f, 0.0f, -12.0f)});
        const auto getMiss = [&] { return Find().point.x / -Find().point.z; }; // 0 exactly at the enemy

        const glm::vec2 stick(0.035f, 1.0f); // 2 degrees beside it
        MoveStick(stick);
        EXPECT_NEAR(getMiss(), stick.x, 1e-3f);
        SetAimAssist(m_registry, true);
        MoveStick(stick);
        EXPECT_LT(getMiss(), stick.x * 0.7f);

        LookAt(glm::vec3(stick.x * 12.0f, 0.0f, -12.0f));
        EXPECT_NEAR(getMiss(), stick.x, 1e-3f);
    }

    TEST(PlayerTests, HullTurnsRoundToTheWayOnlyWhileThePlayerWantsIt)
    {
        entt::registry registry;
        const entt::entity tank = AddPlayer(registry, 0, glm::vec3(0.0f));
        const TankDrive& drive = registry.get<TankDrive>(tank);
        const glm::vec2 left(-1.0f, 0.0f);

        // Where the player aims does not matter.
        ApplyControls(
            registry, 0,
            Input::TankControls{.moveDirection = left, .aimDirection = glm::vec2(0.0f, 1.0f), .isTurningRound = true});
        EXPECT_NEAR(drive.orderedHeading.value_or(0.0f), glm::radians(90.0f), 1e-4f);

        ApplyControls(registry, 0, Input::TankControls{.moveDirection = left});
        EXPECT_FALSE(drive.orderedHeading.has_value());
        ApplyControls(registry, 0, Input::TankControls{.isTurningRound = true}); // The tank stands still
        EXPECT_FALSE(drive.orderedHeading.has_value());
    }

    TEST(PlayerTests, CameraLooksToTheEdgeWhereThePlayerAims)
    {
        entt::registry registry;
        EXPECT_EQ(FindLook(registry), glm::vec2(0.0f));
        AddPlayer(registry, 0, glm::vec3(0.0f));

        ApplyControls(registry, 0, Input::TankControls{.aimPlace = glm::vec2(0.3f, -0.3f)});
        EXPECT_EQ(FindLook(registry), glm::vec2(0.0f));
        ApplyControls(registry, 0, Input::TankControls{.aimPlace = glm::vec2(0.0f, -1.0f)});
        EXPECT_EQ(FindLook(registry), glm::vec2(0.0f, -1.0f));

        // A stick that is let go brings the tank back to the middle.
        ApplyControls(registry, 0, Input::TankControls{.aimDirection = glm::vec2(0.5f, 0.0f)});
        EXPECT_EQ(FindLook(registry), glm::vec2(0.5f, 0.0f));
        ApplyControls(registry, 0, Input::TankControls{});
        EXPECT_EQ(FindLook(registry), glm::vec2(0.0f));

        // Two players share the picture.
        AddPlayer(registry, 1, glm::vec3(0.0f));
        ApplyControls(registry, 0, Input::TankControls{.aimPlace = glm::vec2(1.0f)});
        EXPECT_EQ(FindLook(registry), glm::vec2(0.0f));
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
