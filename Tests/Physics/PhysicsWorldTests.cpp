#include "Physics/PhysicsWorld.h"

#include <glm/geometric.hpp>
#include <glm/vec2.hpp>
#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <optional>
#include <utility>
#include <vector>

namespace SmallCaliber::Physics
{
    namespace
    {
        constexpr float TickSeconds = 1.0f / 60.0f;
        constexpr float Tolerance = 0.001f;

        // The order stays the same for one second.
        void Move(PhysicsWorld& physics, BodyHandle body, const glm::vec3& velocity, float turnSpeed)
        {
            for (int tick = 0; tick < 60; ++tick)
            {
                physics.SetMovement(body, velocity, turnSpeed);
                physics.Step(TickSeconds);
            }
        }
    }

    TEST(PhysicsWorldTests, FreeBoxMovesAsOrdered)
    {
        PhysicsWorld physics;
        const BodyHandle body = physics.AddMovingBox(Box{.position = glm::vec3(1.0f, 0.0f, 2.0f), .heading = 0.5f});
        EXPECT_NEAR(physics.GetState(body).heading, 0.5f, Tolerance);

        Move(physics, body, glm::vec3(3.0f, 0.0f, -4.0f), 1.0f);

        const BodyState state = physics.GetState(body);
        EXPECT_NEAR(glm::distance(state.position, glm::vec3(4.0f, 0.0f, -2.0f)), 0.0f, Tolerance);
        EXPECT_NEAR(state.heading, 1.5f, Tolerance);
        EXPECT_NEAR(glm::distance(state.velocity, glm::vec3(3.0f, 0.0f, -4.0f)), 0.0f, Tolerance);
    }

    TEST(PhysicsWorldTests, BoxCanBePutSomewhereElse)
    {
        PhysicsWorld physics;
        const BodyHandle body = physics.AddMovingBox(Box{});
        Move(physics, body, glm::vec3(3.0f, 0.0f, 0.0f), 1.0f);

        physics.SetPlace(body, glm::vec3(5.0f, 0.0f, -6.0f), 0.5f);
        physics.Step(TickSeconds);

        const BodyState state = physics.GetState(body);
        EXPECT_NEAR(glm::distance(state.position, glm::vec3(5.0f, 0.0f, -6.0f)), 0.0f, Tolerance);
        EXPECT_NEAR(state.heading, 0.5f, Tolerance);
        EXPECT_NEAR(glm::length(state.velocity), 0.0f, Tolerance);
    }

    TEST(PhysicsWorldTests, RoundObstacleStopsABox)
    {
        PhysicsWorld physics;
        physics.AddRoundObstacle(glm::vec3(5.0f, 0.0f, 0.0f), 0.5f);
        const BodyHandle body = physics.AddMovingBox(Box{.size = glm::vec2(2.0f)});

        Move(physics, body, glm::vec3(8.0f, 0.0f, 0.0f), 0.0f);

        EXPECT_NEAR(physics.GetState(body).position.x, 3.5f, 0.05f);
    }

    TEST(PhysicsWorldTests, RestingBoxIsNotPushedAway)
    {
        PhysicsWorld physics;
        const BodyHandle resting = physics.AddMovingBox(Box{.position = glm::vec3(3.0f, 0.0f, 0.0f)});
        const BodyHandle driving = physics.AddMovingBox(Box{});

        for (int tick = 0; tick < 120; ++tick)
        {
            physics.SetMovement(resting, glm::vec3(0.0f), 0.0f);
            physics.SetMovement(driving, glm::vec3(5.0f, 0.0f, 0.0f), 0.0f);
            physics.Step(TickSeconds);
        }

        // Both are one meter long.
        EXPECT_NEAR(glm::distance(physics.GetState(resting).position, glm::vec3(3.0f, 0.0f, 0.0f)), 0.0f, 0.05f);
        EXPECT_NEAR(physics.GetState(resting).heading, 0.0f, 0.02f);
        EXPECT_NEAR(physics.GetState(driving).position.x, 2.0f, 0.05f);

        // As soon as it gets an order, it drives as usual.
        const glm::vec3 before = physics.GetState(resting).position;
        Move(physics, resting, glm::vec3(4.0f, 0.0f, 0.0f), 0.0f);
        EXPECT_NEAR(physics.GetState(resting).position.x - before.x, 4.0f, 0.05f);
    }

    TEST(PhysicsWorldTests, SizeOfAnObstacleIsAlongXAndZ)
    {
        PhysicsWorld physics;
        physics.AddObstacle(Box{.position = glm::vec3(10.0f, 0.0f, 0.0f), .size = glm::vec2(2.0f, 8.0f)});

        // Close to the end of the long side, which is along Z.
        const BodyHandle body = physics.AddMovingBox(Box{.position = glm::vec3(5.0f, 0.0f, 3.0f)});
        Move(physics, body, glm::vec3(8.0f, 0.0f, 0.0f), 0.0f);

        EXPECT_NEAR(physics.GetState(body).position.x, 8.5f, 0.05f);
        EXPECT_NEAR(physics.GetState(body).velocity.x, 0.0f, 0.2f); // Obstacles give way a little, like hard rubber
    }

    TEST(PhysicsWorldTests, NothingLeavesTheBorder)
    {
        for (const glm::vec3& direction : {glm::vec3(1.0f, 0.0f, 1.0f), glm::vec3(-1.0f, 0.0f, -1.0f)})
        {
            PhysicsWorld physics;
            constexpr std::array Corners{glm::vec2(-6.0f, -3.0f), glm::vec2(6.0f, -3.0f), glm::vec2(6.0f, 3.0f),
                                         glm::vec2(-6.0f, 3.0f)};
            physics.AddBorder(Corners);
            const BodyHandle body = physics.AddMovingBox(Box{});
            Move(physics, body, direction * 8.0f, 0.0f);

            const glm::vec3 position = physics.GetState(body).position;
            EXPECT_NEAR(position.x, direction.x * 5.5f, 0.05f);
            EXPECT_NEAR(position.z, direction.z * 2.5f, 0.05f);
        }
    }

    TEST(PhysicsWorldTests, BorderMayHaveAnyShapeAndDirection)
    {
        // The corner at the upper right is missing.
        std::vector Corners{glm::vec2(-10.0f, -10.0f), glm::vec2(0.0f, -10.0f), glm::vec2(0.0f, 0.0f),
                            glm::vec2(10.0f, 0.0f),    glm::vec2(10.0f, 10.0f), glm::vec2(-10.0f, 10.0f)};
        for (int direction = 0; direction < 2; ++direction)
        {
            PhysicsWorld physics;
            physics.AddBorder(Corners);
            const BodyHandle upper = physics.AddMovingBox(Box{.position = glm::vec3(-5.0f, 0.0f, -5.0f)});
            const BodyHandle right = physics.AddMovingBox(Box{.position = glm::vec3(5.0f, 0.0f, 5.0f)});

            // Against the sides of the inner corner.
            Move(physics, upper, glm::vec3(8.0f, 0.0f, 0.0f), 0.0f);
            EXPECT_NEAR(physics.GetState(upper).position.x, -0.5f, 0.05f);

            Move(physics, right, glm::vec3(0.0f, 0.0f, -8.0f), 0.0f);
            EXPECT_NEAR(physics.GetState(right).position.z, 0.5f, 0.05f);
            std::ranges::reverse(Corners);
        }
    }

    TEST(PhysicsWorldTests, BorderCanBeATriangle)
    {
        constexpr std::array Corners{glm::vec2(-10.0f, 10.0f), glm::vec2(0.0f, -10.0f), glm::vec2(10.0f, 10.0f)};
        PhysicsWorld physics;
        physics.AddBorder(Corners);
        const BodyHandle body = physics.AddMovingBox(Box{});
        Move(physics, body, glm::vec3(0.0f, 0.0f, 12.0f), 0.0f);

        EXPECT_NEAR(physics.GetState(body).position.z, 9.5f, 0.05f);
    }

    TEST(PhysicsWorldTests, FindsObstaclesButNotMovingBoxes)
    {
        PhysicsWorld physics;
        physics.AddObstacle(Box{.position = glm::vec3(0.0f, 0.0f, -5.0f)});
        static_cast<void>(physics.AddMovingBox(Box{.position = glm::vec3(5.0f, 0.0f, 0.0f)}));

        const std::optional<glm::vec3> side = physics.FindObstacle(glm::vec3(0.0f), glm::vec3(0.0f, 0.0f, -6.0f));
        ASSERT_TRUE(side.has_value());
        EXPECT_NEAR(side->z, 1.0f, Tolerance); // It looks back to the first point

        EXPECT_FALSE(physics.FindObstacle(glm::vec3(0.0f), glm::vec3(0.0f, 0.0f, -4.0f)).has_value()); // Too short
        EXPECT_FALSE(physics.FindObstacle(glm::vec3(0.0f), glm::vec3(8.0f, 0.0f, 0.0f)).has_value());
    }

    TEST(PhysicsWorldTests, ShellHitsTheNearestThingButNotTheOneThatFiredIt)
    {
        PhysicsWorld physics;
        const BodyHandle shooter = physics.AddMovingBox(Box{});
        const BodyHandle target = physics.AddMovingBox(Box{.position = glm::vec3(0.0f, 0.0f, -5.0f)});
        physics.AddObstacle(Box{.position = glm::vec3(0.0f, 0.0f, -9.0f)});

        const std::optional<Hit> hit = physics.FindHit(glm::vec3(0.0f), glm::vec3(0.0f, 0.0f, -20.0f), shooter);
        ASSERT_TRUE(hit.has_value());
        EXPECT_NEAR(hit->position.z, -4.5f, Tolerance);
        EXPECT_NEAR(hit->side.z, 1.0f, Tolerance); // Back to the shooter
        EXPECT_EQ(hit->body, target);

        EXPECT_FALSE(physics.FindHit(glm::vec3(0.0f), glm::vec3(0.0f, 0.0f, -3.0f), shooter).has_value()); // Too short
    }

    TEST(PhysicsWorldTests, ShellFliesOverLowObstaclesWaterAndTheBorder)
    {
        PhysicsWorld physics;
        physics.AddObstacle(Box{.position = glm::vec3(0.0f, 0.0f, -3.0f)}, ObstacleHeight::Low);
        static_cast<void>(physics.AddRoundObstacle(glm::vec3(0.0f, 0.0f, -6.0f), 0.5f, ObstacleHeight::Low));
        physics.AddOutline(std::vector<glm::vec2>{{-4.0f, -8.0f}, {4.0f, -8.0f}, {4.0f, -10.0f}, {-4.0f, -10.0f}});
        physics.AddBorder(std::vector<glm::vec2>{{-12.0f, -12.0f}, {12.0f, -12.0f}, {12.0f, 12.0f}, {-12.0f, 12.0f}});

        EXPECT_FALSE(physics.FindHit(glm::vec3(0.0f), glm::vec3(0.0f, 0.0f, -20.0f), BodyHandle{}).has_value());

        // Tanks do not get over them.
        const BodyHandle tank = physics.AddMovingBox(Box{});
        Move(physics, tank, glm::vec3(0.0f, 0.0f, -8.0f), 0.0f);
        EXPECT_NEAR(physics.GetState(tank).position.z, -2.0f, 0.05f);
    }

    TEST(PhysicsWorldTests, WorldCanBeMovedToAnotherObject)
    {
        PhysicsWorld first;
        const BodyHandle body = first.AddMovingBox(Box{});
        PhysicsWorld second = std::move(first);

        Move(second, body, glm::vec3(1.0f, 0.0f, 0.0f), 0.0f);
        EXPECT_NEAR(second.GetState(body).position.x, 1.0f, Tolerance);
    }

    TEST(PhysicsWorldTests, OutlineStopsBoxesFromOutsideInBothDirections)
    {
        std::vector<glm::vec2> points{{3.0f, -4.0f}, {3.0f, 0.0f}, {3.0f, 4.0f}, {6.0f, 4.0f}, {6.0f, -4.0f}};
        for (int direction = 0; direction < 2; ++direction)
        {
            PhysicsWorld physics;
            physics.AddOutline(points);

            const BodyHandle body = physics.AddMovingBox(Box{});
            Move(physics, body, glm::vec3(8.0f, 0.0f, 0.0f), 0.0f);
            EXPECT_NEAR(physics.GetState(body).position.x, 2.5f, 0.05f);

            // It slides along the line, also over its corners.
            const BodyHandle sliding = physics.AddMovingBox(Box{.position = glm::vec3(2.4f, 0.0f, 2.0f)});
            physics.SetPlace(body, glm::vec3(-20.0f, 0.0f, 0.0f), 0.0f);
            Move(physics, sliding, glm::vec3(3.0f, 0.0f, -3.0f), 0.0f);
            EXPECT_NEAR(physics.GetState(sliding).position.z, -1.0f, 0.1f);

            std::ranges::reverse(points);
        }
    }

    TEST(PhysicsWorldTests, OnlyShellsMeetATarget)
    {
        PhysicsWorld physics;
        const BodyHandle target = physics.AddTarget(Box{.position = glm::vec3(0.0f, 0.0f, -5.0f)});
        const BodyHandle box = physics.AddMovingBox(Box{});
        const glm::vec3 end(0.0f, 0.0f, -10.0f);

        const std::optional<Hit> hit = physics.FindHit(glm::vec3(0.0f), end, box);
        ASSERT_TRUE(hit.has_value());
        EXPECT_EQ(hit->body, target);
        EXPECT_FALSE(physics.FindObstacle(glm::vec3(0.0f), end).has_value());

        for (int tick = 0; tick < 60; ++tick)
        {
            physics.SetMovement(box, end, 0.0f);
            physics.Step(1.0f / 60.0f);
        }
        EXPECT_NEAR(physics.GetState(box).position.z, -10.0f, 0.01f);

        physics.SetObstacleActive(target, false);
        EXPECT_FALSE(physics.FindHit(glm::vec3(0.0f), end, box).has_value());
    }
}
