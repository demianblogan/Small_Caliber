#include "Gameplay/FlyingShells.h"

#include <glm/geometric.hpp>
#include <glm/vec4.hpp>
#include <gtest/gtest.h>

#include <optional>
#include <vector>

namespace SmallCaliber::Gameplay
{
    namespace
    {
        constexpr float Tick = 1.0f / 60.0f; // In seconds
        constexpr float Height = 1.5f;

        // Flies to -Z.
        constexpr Shell TestShell{.position = glm::vec3(0.0f, Height, 0.0f), .speed = 30.0f, .range = 20.0f};

        Renderer::Scene Collect(const FlyingShells& shells, float interpolationFactor = 1.0f)
        {
            Renderer::Scene scene;
            shells.Collect(Renderer::ModelHandle{}, interpolationFactor, scene);

            return scene;
        }

        glm::vec3 FindPlace(const FlyingShells& shells, float interpolationFactor = 1.0f)
        {
            return glm::vec3(Collect(shells, interpolationFactor).objects.at(0).transform[3]);
        }

        // Where the shell was seen last.
        glm::vec3 FlyToTheEnd(FlyingShells& shells, const Physics::PhysicsWorld& physics)
        {
            glm::vec3 place(0.0f);
            for (int tick = 0; tick < 600 && shells.GetCount() > 0; ++tick)
            {
                place = FindPlace(shells);
                shells.Update(physics, Tick);
            }
            EXPECT_EQ(shells.GetCount(), 0);

            return place;
        }
    }

    TEST(FlyingShellsTests, ShellFliesStraightAndThePictureIsBetweenTheTicks)
    {
        const Physics::PhysicsWorld physics;
        FlyingShells shells;
        shells.Fire(TestShell);
        EXPECT_EQ(FindPlace(shells), TestShell.position);

        shells.Update(physics, 0.1f);
        EXPECT_NEAR(glm::distance(FindPlace(shells), glm::vec3(0.0f, Height, -3.0f)), 0.0f, 1e-4f);
        EXPECT_NEAR(glm::distance(FindPlace(shells, 0.5f), glm::vec3(0.0f, Height, -1.5f)), 0.0f, 1e-4f);
    }

    TEST(FlyingShellsTests, ShellReachesTheGroundAtTheEndOfItsRange)
    {
        const Physics::PhysicsWorld physics;
        FlyingShells shells;
        shells.Fire(TestShell);

        EXPECT_NEAR(glm::distance(FlyToTheEnd(shells, physics), glm::vec3(0.0f, 0.0f, -20.0f)), 0.0f, 1e-3f);
    }

    TEST(FlyingShellsTests, ShellEndsAtTheThingThatItHits)
    {
        Physics::PhysicsWorld physics;
        physics.AddObstacle(Physics::Box{.position = glm::vec3(0.0f, 0.0f, -8.0f), .size = glm::vec2(2.0f)});
        FlyingShells shells;
        shells.Fire(TestShell);

        EXPECT_NEAR(glm::distance(FlyToTheEnd(shells, physics), glm::vec3(0.0f, Height, -7.0f)), 0.0f, 0.02f);
    }

    TEST(FlyingShellsTests, HitTellsWhatWasHit)
    {
        Physics::PhysicsWorld physics;
        const Physics::BodyHandle wall =
            physics.AddObstacle(Physics::Box{.position = glm::vec3(0.0f, 0.0f, -8.0f), .size = glm::vec2(2.0f)});
        FlyingShells shells;
        shells.Fire(TestShell);
        EXPECT_TRUE(shells.Update(physics, 0.1f).empty());

        const std::vector<ShellHit> hits = shells.Update(physics, 0.2f);
        ASSERT_EQ(hits.size(), 1);
        EXPECT_EQ(hits[0].body, wall);
        EXPECT_NEAR(glm::distance(hits[0].position, glm::vec3(0.0f, Height, -7.0f)), 0.0f, 0.02f);
        EXPECT_NEAR(hits[0].side.z, 1.0f, 1e-3f);
        EXPECT_TRUE(shells.Update(physics, 0.1f).empty()); // Only once

        shells.Fire(Shell{.position = glm::vec3(20.0f, Height, 0.0f), .speed = 30.0f, .range = 20.0f});
        const std::vector<ShellHit> groundHits = shells.Update(physics, 1.0f);
        ASSERT_EQ(groundHits.size(), 1);
        EXPECT_EQ(groundHits[0].body, Physics::BodyHandle{});
        EXPECT_NEAR(groundHits[0].position.y, 0.0f, 1e-3f);
    }

    TEST(FlyingShellsTests, ShellPointsWhereItFlies)
    {
        const Physics::PhysicsWorld physics;
        FlyingShells shells;
        shells.Fire(TestShell);

        const auto findDirection = [&] { return -glm::vec3(Collect(shells).objects.at(0).transform[2]); };
        EXPECT_NEAR(glm::distance(findDirection(), TestShell.direction), 0.0f, 1e-3f);

        shells.Update(physics, 0.6f); // It falls already
        EXPECT_LT(findDirection().y, -0.05f);
        EXPECT_NEAR(glm::length(findDirection()), 1.0f, 1e-3f);
    }

    TEST(FlyingShellsTests, TailIsNotLongerThanTheWay)
    {
        const Physics::PhysicsWorld physics;
        FlyingShells shells;
        shells.Fire(TestShell);
        EXPECT_EQ(Collect(shells).glows.size(), 1); // Only the glow around the shell

        shells.Update(physics, 0.05f);
        EXPECT_NEAR(Collect(shells).glows.at(0).halfLength, 0.75f, 1e-4f);
        shells.Update(physics, 0.2f);
        EXPECT_NEAR(Collect(shells).glows.at(0).halfLength, 1.5f, 1e-4f);
    }

    TEST(FlyingShellsTests, EveryShellHasItsOwnNumber)
    {
        FlyingShells shells;
        shells.Fire(TestShell);
        shells.Fire(TestShell);

        const Renderer::Scene scene = Collect(shells);
        EXPECT_NE(scene.objects.at(0).id, scene.objects.at(1).id);
    }
}
