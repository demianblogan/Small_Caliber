#include "Core/Math/Angle.h"
#include "Gameplay/AimAssist.h"
#include "Gameplay/Enemy.h"
#include "Gameplay/TankDriving.h"
#include "Physics/PhysicsWorld.h"
#include "World/Components.h"

#include <glm/geometric.hpp>
#include <glm/trigonometric.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <gtest/gtest.h>

#include <cmath>

namespace SmallCaliber::Gameplay
{
    // The player stands at the origin.
    class AimAssistTests : public testing::Test
    {
    protected:
        AimAssistTests()
        {
            m_registry.emplace<World::Placement>(m_player);
        }

        entt::entity AddEnemy(const glm::vec3& position)
        {
            const entt::entity enemy = m_registry.create();
            m_registry.emplace<Enemy>(enemy);
            m_registry.emplace<TankDrive>(enemy);
            m_registry.emplace<World::Placement>(enemy, World::Placement{.position = position});

            return enemy;
        }

        // Takes the heading of the stick and returns the one of the aim, both in degrees. 0 is -Z, 90 is -X.
        [[nodiscard]] float Assist(float stick) const
        {
            const float heading = glm::radians(stick);
            const glm::vec3 direction =
                AssistAim(m_registry, m_physics, m_player, glm::vec3(-std::sin(heading), 0.0f, -std::cos(heading)), 20.0f);

            return stick + glm::degrees(Core::CalculateTurn(heading, std::atan2(-direction.x, -direction.z)));
        }

        entt::registry m_registry;
        Physics::PhysicsWorld m_physics;
        entt::entity m_player = m_registry.create();
    };

    TEST_F(AimAssistTests, WithoutEnemiesTheAimIsTheStick)
    {
        EXPECT_NEAR(Assist(30.0f), 30.0f, 0.01f);
    }

    TEST_F(AimAssistTests, AimIsPulledToAnEnemyNearItButNotToOneFarAside)
    {
        AddEnemy(glm::vec3(0.0f, 0.0f, -12.0f));

        EXPECT_NEAR(Assist(0.0f), 0.0f, 0.01f);
        EXPECT_LT(Assist(2.0f), 1.3f);
        EXPECT_GT(Assist(2.0f), 0.5f);
        EXPECT_NEAR(Assist(-2.0f), -Assist(2.0f), 0.01f);
        EXPECT_LT(Assist(8.0f), 6.0f); // 0.5 m beside its hull
        EXPECT_NEAR(Assist(15.0f), 15.0f, 0.01f);
    }

    TEST_F(AimAssistTests, AimNeverJumpsOrTurnsBackWhileTheStickTurns)
    {
        AddEnemy(glm::vec3(0.0f, 0.0f, -12.0f));
        AddEnemy(glm::vec3(1.6f, 0.0f, -12.0f));
        AddEnemy(glm::vec3(-9.0f, 0.0f, -9.0f));
        AddEnemy(glm::vec3(-11.0f, 0.0f, -10.0f)); // 3 degrees beside the one before it

        constexpr float Step = 0.25f;
        for (float stick = -60.0f; stick < 90.0f; stick += Step)
        {
            const float way = Assist(stick + Step) - Assist(stick);
            EXPECT_GT(way, 0.0f) << stick;
            EXPECT_LT(way, Step * 2.0f) << stick;
        }
    }

    TEST_F(AimAssistTests, AimAheadOfAnEnemyIsNotDisturbed)
    {
        const entt::entity enemy = AddEnemy(glm::vec3(0.0f, 0.0f, -12.0f));
        m_registry.get<TankDrive>(enemy).speed = 6.0f;
        m_registry.get<World::Placement>(enemy).heading = glm::radians(90.0f); // To the left

        // A shell would meet it at 8.5 degrees.
        EXPECT_NEAR(Assist(0.0f), 0.0f, 0.01f);
        EXPECT_NEAR(Assist(4.0f), 4.0f, 0.01f);
        EXPECT_NEAR(Assist(8.0f), 8.0f, 0.01f);
        EXPECT_LT(Assist(12.0f), 11.0f);
        EXPECT_GT(Assist(-4.0f), -3.0f);
    }

    TEST_F(AimAssistTests, EnemyIsAheadAlsoBesideItsHull)
    {
        AddEnemy(glm::vec3(0.0f, 0.0f, -12.0f));

        EXPECT_TRUE(IsEnemyAhead(m_registry, m_physics, m_player, glm::normalize(glm::vec3(0.2f, 0.0f, -1.0f)), 20.0f));
        EXPECT_FALSE(IsEnemyAhead(m_registry, m_physics, m_player, glm::normalize(glm::vec3(1.0f, 0.0f, -1.0f)), 20.0f));
        EXPECT_FALSE(IsEnemyAhead(m_registry, m_physics, m_player, glm::vec3(0.0f, 0.0f, -1.0f), 10.0f));
    }

    TEST_F(AimAssistTests, EnemyBehindAWallOrTooFarAwayDoesNotCount)
    {
        AddEnemy(glm::vec3(0.0f, 0.0f, -12.0f));
        AddEnemy(glm::vec3(-25.0f, 0.0f, 0.0f));
        m_physics.AddObstacle(Physics::Box{.position = glm::vec3(0.0f, 0.0f, -6.0f), .size = glm::vec2(6.0f, 1.0f)});

        EXPECT_NEAR(Assist(2.0f), 2.0f, 0.01f);
        EXPECT_NEAR(Assist(88.0f), 88.0f, 0.01f);
    }
}
