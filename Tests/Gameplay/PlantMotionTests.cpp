#include "Gameplay/PlantMotion.h"
#include "Gameplay/TankDriving.h"
#include "Gameplay/TankRig.h"
#include "Physics/PhysicsWorld.h"
#include "World/Components.h"

#include <glm/geometric.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <vector>

namespace SmallCaliber::Gameplay
{
    // A tank drives from the middle of the world up to a plant, which is at -Z.
    class PlantMotionTests : public testing::Test
    {
    protected:
        static constexpr float TickTime = 1.0f / 60.0f;
        static constexpr float PlantDistance = 8.0f;
        static constexpr glm::vec2 HullSize{2.4f, 3.8f};

        void SetUp() override
        {
            m_tank = m_registry.create();
            m_registry.emplace<World::Placement>(m_tank);
            m_registry.emplace<TankDrive>(m_tank);
            m_registry.emplace<TankRig>(m_tank, TankRig{.hullSize = HullSize});
            m_registry.emplace<Physics::BodyHandle>(m_tank, m_physics.AddMovingBox(Physics::Box{.size = HullSize}));
        }

        entt::entity AddPlant(PlantKind kind, float x = 0.0f)
        {
            const std::array places{PlantPlace{.kind = kind, .x = x, .z = -PlantDistance}};
            AddPlants(m_registry, m_physics, PlantModels{}, places);

            return m_registry.view<Plant>().front();
        }

        // +Y is up on the screen, which is -Z.
        void Drive(const glm::vec2& direction, float seconds)
        {
            m_registry.get<TankDrive>(m_tank).moveDirection = direction;
            for (float time = 0.0f; time < seconds; time += TickTime)
            {
                DriveTanks(m_registry, m_physics, TickTime);
                m_physics.Step(TickTime);
                MoveTanks(m_registry, m_physics, TickTime);
                m_debris.Update(TickTime);
                m_blows.append_range(MovePlants(m_registry, m_physics, m_ground, TickTime, m_random, m_debris));
            }
        }

        float GetTankZ() const
        {
            return m_registry.get<World::Placement>(m_tank).position.z;
        }

        entt::registry m_registry;
        Physics::PhysicsWorld m_physics;
        World::GroundMap m_ground{glm::vec2(64.0f)};
        Core::RandomGenerator m_random;
        FlyingDebris m_debris;
        std::vector<TreeBlow> m_blows;
        entt::entity m_tank = entt::null;
    };

    constexpr glm::vec2 Up(0.0f, 1.0f);
    constexpr glm::vec2 Down(0.0f, -1.0f);
    constexpr glm::vec2 Stop(0.0f, 0.0f);

    TEST_F(PlantMotionTests, BlastPushesPlantsAwayWhenItsRingReachesThem)
    {
        for (const PlantKind kind : {PlantKind::Oak, PlantKind::Hazel})
        {
            m_registry.clear<Plant>();
            const entt::entity entity = AddPlant(kind);
            ShockWaves waves;
            waves.Add(glm::vec2(0.0f, -PlantDistance + 3.0f), 1.0f);

            float farthest = 0.0f;
            for (int tick = 0; tick < 240; ++tick)
            {
                waves.Update(TickTime);
                PushPlants(m_registry, waves.GetBlasts(), m_ground, m_random, m_debris);
                MovePlants(m_registry, m_physics, m_ground, TickTime, m_random, m_debris);
                const PlantShape& shape = m_registry.get<Plant>(entity).shape;
                farthest = std::min(farthest, shape.lean.y + shape.sway.y);
                if (tick == 2)
                    EXPECT_EQ(farthest, 0.0f); // The ring is still on its way
            }

            EXPECT_LT(farthest, -0.02f); // To -Z, away from the blast
            const PlantShape& shape = m_registry.get<Plant>(entity).shape;
            EXPECT_NEAR(glm::length(shape.lean + shape.sway), 0.0f, 0.01f);
            EXPECT_EQ(shape.crush, 0.0f);
        }
    }

    TEST_F(PlantMotionTests, ShellFellsASmallTreeButNotABigOne)
    {
        for (const PlantKind kind : {PlantKind::Birch, PlantKind::Oak})
        {
            const entt::entity tree = AddPlant(kind);
            const Plant& plant = m_registry.get<Plant>(tree);
            const glm::vec3 direction(1.0f, 0.0f, 0.0f);
            const ShellHit hit{
                .position = glm::vec3(-0.2f, 1.4f, -PlantDistance), .direction = direction, .body = *plant.obstacle};
            FellTrees(m_registry, m_physics, hit, m_ground, m_random, m_debris);

            EXPECT_EQ(plant.isFelled, kind == PlantKind::Birch);
            if (plant.isFelled)
            {
                EXPECT_EQ(plant.fallDirection, glm::vec2(1.0f, 0.0f));
                EXPECT_FALSE(m_physics.FindObstacle(glm::vec3(0.0f), glm::vec3(0.0f, 0.0f, -10.0f)).has_value());
                Drive(Stop, 2.0f);
                EXPECT_GT(plant.shape.lean.x, 1.3f);
            }
            m_registry.destroy(tree);
        }
    }

    TEST_F(PlantMotionTests, ShellBrushesABushOnceAndFliesOn)
    {
        const entt::entity bush = AddPlant(PlantKind::Hazel);
        const auto fly = [&](float x, float from, float to)
        {
            const std::array ways{ShellWay{.from = {x, 1.4f, from}, .to = {x, 1.4f, to}}};
            const std::size_t count = m_debris.GetCount();
            BrushPlants(m_registry, ways, m_ground, m_random, m_debris);

            return m_debris.GetCount() - count;
        };

        EXPECT_EQ(fly(0.0f, -6.0f, -7.0f), 0);
        EXPECT_GT(fly(0.0f, -7.0f, -8.5f), 5);
        EXPECT_LT(m_registry.get<Plant>(bush).leanSpeed.y, -1.0f); // Away from the gun
        EXPECT_EQ(fly(0.0f, -8.5f, -9.5f), 0);
        EXPECT_EQ(fly(2.0f, -7.0f, -8.5f), 0);
    }

    TEST_F(PlantMotionTests, BigTreeStopsTheTankAndTrembles)
    {
        const entt::entity tree = AddPlant(PlantKind::Oak);

        float farthestLean = 0.0f;
        for (int tick = 0; tick < 120; ++tick)
        {
            Drive(Up, TickTime * 0.5f);
            farthestLean = std::max(farthestLean, glm::length(m_registry.get<Plant>(tree).shape.lean));
        }

        EXPECT_NEAR(GetTankZ(), -(PlantDistance - 0.5f - HullSize.y * 0.5f), 0.1f);
        EXPECT_GT(farthestLean, 0.02f);
        EXPECT_LT(farthestLean, 0.12f);

        Drive(Stop, 5.0f);
        EXPECT_LT(glm::length(m_registry.get<Plant>(tree).shape.lean), 0.002f);
    }

    TEST_F(PlantMotionTests, BigTreeLosesAFewLeavesWithEveryBlow)
    {
        AddPlant(PlantKind::Pine);
        Drive(Up, 1.5f);
        const std::size_t firstLeaves = m_debris.GetCount();
        EXPECT_GE(firstLeaves, 5);
        EXPECT_LE(firstLeaves, 30);

        // Pushing on does nothing more.
        Drive(Up, 8.0f);
        EXPECT_EQ(m_debris.GetCount(), 0);

        Drive(Down, 1.0f);
        Drive(Up, 1.5f);
        EXPECT_GE(m_debris.GetCount(), 5);
    }

    TEST_F(PlantMotionTests, SmallTreeFallsAwayFromTheTankAndIsGoneLater)
    {
        const entt::entity tree = AddPlant(PlantKind::Birch);
        Drive(Up, 0.5f);
        EXPECT_FALSE(m_registry.get<Plant>(tree).isFelled);

        Drive(Up, 2.0f);
        EXPECT_LT(GetTankZ(), -PlantDistance); // It does not stop the tank
        EXPECT_LT(m_registry.get<Plant>(tree).shape.lean.y, -1.2f);
        EXPECT_FALSE(m_registry.all_of<World::Hidden>(tree));

        Drive(Stop, 6.0f);
        EXPECT_TRUE(m_registry.all_of<World::Hidden>(tree));

        ResetPlants(m_registry, m_physics);
        EXPECT_FALSE(m_registry.all_of<World::Hidden>(tree));
        EXPECT_TRUE(m_physics.FindObstacle(glm::vec3(0.0f, 0.0f, -PlantDistance + 1.0f), glm::vec3(0.0f, 0.0f, -PlantDistance))
                        .has_value());
        EXPECT_EQ(m_registry.get<Plant>(tree).shape.lean, glm::vec2(0.0f));
    }

    TEST_F(PlantMotionTests, BigTreeTakesTheWholeSpeed)
    {
        AddPlant(PlantKind::Oak);
        Drive(Up, 3.0f);

        glm::vec3 lost(0.0f);
        for (const TreeBlow& blow : m_blows)
        {
            EXPECT_EQ(blow.tank, m_tank);
            lost += blow.lostVelocity;
        }
        EXPECT_NEAR(lost.z, -TankHandling{}.maxSpeed, 0.8f);
    }

    TEST_F(PlantMotionTests, SmallTreeSlowsTheTankDownOnlyALittleAndOnce)
    {
        AddPlant(PlantKind::Birch);
        float slowest = TankHandling{}.maxSpeed;
        Drive(Up, 0.75f);
        for (int tick = 0; tick < 60; ++tick)
        {
            Drive(Up, TickTime * 0.5f);
            slowest = std::min(slowest, m_registry.get<TankDrive>(m_tank).speed);
        }

        ASSERT_EQ(m_blows.size(), 1);
        EXPECT_LT(m_blows.front().lostVelocity.z, -2.0f);
        EXPECT_NEAR(slowest, TankHandling{}.maxSpeed * 0.65f, 0.1f);
        EXPECT_FLOAT_EQ(m_registry.get<TankDrive>(m_tank).speed, TankHandling{}.maxSpeed);
    }

    TEST_F(PlantMotionTests, SmallTreeStopsASlowTank)
    {
        const entt::entity tree = AddPlant(PlantKind::Spruce);
        Drive(Up * 0.3f, 6.0f);
        EXPECT_FALSE(m_registry.get<Plant>(tree).isFelled);
        EXPECT_NEAR(GetTankZ(), -(PlantDistance - 0.16f - HullSize.y * 0.5f), 0.1f);

        // From here it cannot get faster, however hard it pushes.
        Drive(Up, 3.0f);
        EXPECT_FALSE(m_registry.get<Plant>(tree).isFelled);

        // But a short run is enough.
        Drive(Down, 0.5f);
        Drive(Up, 2.0f);
        EXPECT_TRUE(m_registry.get<Plant>(tree).isFelled);
        EXPECT_LT(GetTankZ(), -PlantDistance);
    }

    TEST_F(PlantMotionTests, SmallTreeAtTheSideDoesNotFall)
    {
        const entt::entity tree = AddPlant(PlantKind::Birch, HullSize.x * 0.5f + 0.15f);
        Drive(Up, 3.0f);

        EXPECT_FALSE(m_registry.get<Plant>(tree).isFelled);
        EXPECT_LT(GetTankZ(), -PlantDistance - 5.0f);
    }

    TEST_F(PlantMotionTests, WhatLiesOnTheGroundFeelsNoWind)
    {
        const entt::entity bush = AddPlant(PlantKind::Hazel);
        PosePlants(m_registry, 1.0f);
        EXPECT_FLOAT_EQ(m_registry.get<World::Appearance>(bush).windShare, 1.0f);

        Drive(Up, 3.0f);
        PosePlants(m_registry, 1.0f);
        EXPECT_FLOAT_EQ(m_registry.get<World::Appearance>(bush).windShare, 0.0f);

        ResetPlants(m_registry, m_physics);
        PosePlants(m_registry, 1.0f);
        EXPECT_FLOAT_EQ(m_registry.get<World::Appearance>(bush).windShare, 1.0f);
    }

    TEST_F(PlantMotionTests, BushIsPressedDownAndStaysSo)
    {
        const entt::entity bush = AddPlant(PlantKind::Hazel);
        Drive(Up, 3.0f);

        EXPECT_LT(GetTankZ(), -PlantDistance - 5.0f);
        EXPECT_FLOAT_EQ(m_registry.get<Plant>(bush).shape.crush, 1.0f);
        EXPECT_FALSE(m_registry.all_of<World::Hidden>(bush));

        PosePlants(m_registry, 1.0f);
        const glm::mat4& crown = m_registry.get<World::Pose>(bush).nodeTransforms.at(0);
        EXPECT_LT((crown * glm::vec4(0.0f, 1.0f, 0.0f, 1.0f)).y, 0.5f);
    }

    TEST_F(PlantMotionTests, BushAtTheSideIsOnlyBentAway)
    {
        const entt::entity bush = AddPlant(PlantKind::Hazel, HullSize.x * 0.5f + 0.8f);
        Drive(Up, 3.0f);

        const PlantShape& shape = m_registry.get<Plant>(bush).shape;
        EXPECT_GT(shape.crush, 0.1f);
        EXPECT_LT(shape.crush, 0.7f);
        EXPECT_GT(shape.lean.x, 0.1f);
    }

    TEST_F(PlantMotionTests, LeanTurnsTheTopInTheWorldWhateverTheHeading)
    {
        const entt::entity tree = AddPlant(PlantKind::Birch);
        World::Placement& placement = m_registry.get<World::Placement>(tree);
        placement.heading = 1.0f;
        Plant& plant = m_registry.get<Plant>(tree);
        plant.shape.lean = plant.previousShape.lean = glm::vec2(0.5f, 0.0f);
        PosePlants(m_registry, 1.0f);

        const glm::vec4 top = m_registry.get<World::Pose>(tree).nodeTransforms.at(1) * glm::vec4(0.0f, 1.0f, 0.0f, 1.0f);
        const float x = top.x * std::cos(placement.heading) + top.z * std::sin(placement.heading);
        const float z = -top.x * std::sin(placement.heading) + top.z * std::cos(placement.heading);
        EXPECT_NEAR(x, std::sin(0.5f), 0.001f);
        EXPECT_NEAR(z, 0.0f, 0.001f);
    }

    TEST_F(PlantMotionTests, CrownFadesOnlyWhileItHidesATank)
    {
        const entt::entity tree = AddPlant(PlantKind::Oak);
        const auto getFade = [&](const glm::vec3& tankPosition)
        {
            // The camera looks from above and from below on the screen, as in the game.
            m_registry.get<World::Placement>(m_tank).position = tankPosition;
            for (int tick = 0; tick < 30; ++tick)
                FadeCrowns(m_registry, tankPosition + glm::vec3(0.0f, 32.0f, 18.0f), TickTime);

            return m_registry.get<Plant>(tree).shape.fade;
        };

        // The crown covers what is behind the tree, and leaves free what is as far in front of it.
        EXPECT_FLOAT_EQ(getFade(glm::vec3(0.0f, 0.0f, -PlantDistance - 3.0f)), 1.0f);
        EXPECT_FLOAT_EQ(getFade(glm::vec3(0.0f, 0.0f, -PlantDistance + 5.0f)), 0.0f);
        EXPECT_FLOAT_EQ(getFade(glm::vec3(10.0f, 0.0f, -PlantDistance)), 0.0f);
    }

    TEST_F(PlantMotionTests, CrownFadesSoftlyAndTheTrunkStays)
    {
        const entt::entity tree = AddPlant(PlantKind::Oak);
        const glm::vec3 behind(0.0f, 0.0f, -PlantDistance - 3.0f);
        m_registry.get<World::Placement>(m_tank).position = behind;
        FadeCrowns(m_registry, behind + glm::vec3(0.0f, 32.0f, 18.0f), TickTime);
        PosePlants(m_registry, 1.0f);

        const World::Transparency& transparency = m_registry.get<World::Transparency>(tree);
        EXPECT_EQ(transparency.firstNode, 1);
        EXPECT_LT(transparency.opacity, 1.0f);
        EXPECT_GT(transparency.opacity, 0.9f);
    }

    TEST_F(PlantMotionTests, OnlyBigTreesFade)
    {
        const entt::entity bush = AddPlant(PlantKind::Hazel);
        EXPECT_FALSE(m_registry.all_of<World::Transparency>(bush));
        m_registry.destroy(bush);

        const entt::entity smallTree = AddPlant(PlantKind::Birch);
        EXPECT_FALSE(m_registry.all_of<World::Transparency>(smallTree));
        m_registry.destroy(smallTree);

        EXPECT_TRUE(m_registry.all_of<World::Transparency>(AddPlant(PlantKind::Pine)));
    }
}
