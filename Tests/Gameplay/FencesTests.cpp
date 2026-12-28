#include "Gameplay/Fences.h"
#include "Gameplay/Props.h"
#include "Gameplay/TankDriving.h"
#include "Gameplay/TankRig.h"
#include "Physics/PhysicsWorld.h"
#include "Renderer/ModelData.h"
#include "World/Components.h"

#include <glm/geometric.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <filesystem>
#include <format>
#include <stdexcept>
#include <utility>
#include <vector>

namespace SmallCaliber::Gameplay
{
    // A tank drives from the middle of the world towards -Z, where a fence of three sections crosses its way.
    class FencesTests : public testing::Test
    {
    protected:
        static constexpr float TickTime = 1.0f / 60.0f;
        static constexpr float FenceDistance = 8.0f;

        void SetUp() override
        {
            PropModels models;
            for (const PropKind kind : {PropKind::RailFence, PropKind::RailFencePost})
            {
                const auto model = Renderer::LoadModel(std::filesystem::path(ASSETS_DIRECTORY) / "Models" /
                                                       std::format("{}.glb", PropNames[std::to_underlying(kind)]));
                ASSERT_TRUE(model.has_value()) << model.error();
                models.fencePieces[std::to_underlying(kind)] = FindFencePieces(*model);
            }

            // Posts at -5, -3, -1 and 1; the hull is 2.4 m wide and reaches from -2.2 to 0.2.
            std::vector<PropPlace> places;
            AddFence(FenceRow{.section = PropKind::RailFence, .x = -5.0f, .z = -FenceDistance, .sectionCount = 3}, places);
            AddProps(m_registry, m_physics, models, places);

            constexpr glm::vec2 HullSize(2.4f, 3.8f);
            constexpr glm::vec3 Start(-1.0f, 0.0f, 0.0f);
            m_tank = m_registry.create();
            m_registry.emplace<World::Placement>(m_tank, World::Placement{.position = Start});
            m_registry.emplace<TankDrive>(m_tank);
            m_registry.emplace<TankRig>(m_tank, TankRig{.hullSize = HullSize});
            m_registry.emplace<Physics::BodyHandle>(m_tank,
                                                    m_physics.AddMovingBox(Physics::Box{.position = Start, .size = HullSize}));
        }

        void Drive(const glm::vec2& direction, float seconds)
        {
            m_registry.get<TankDrive>(m_tank).moveDirection = direction;
            for (float time = 0.0f; time < seconds; time += TickTime)
            {
                DriveTanks(m_registry, m_physics, TickTime);
                m_physics.Step(TickTime);
                MoveTanks(m_registry, m_physics, TickTime);
                BreakFences(m_registry, m_physics, m_ground, TickTime, m_random, m_debris);
            }
        }

        // The entity whose middle is at this place.
        const Fence& GetFence(float x) const
        {
            for (const auto [entity, fence, placement] : m_registry.view<const Fence, const World::Placement>().each())
                if (std::abs(placement.position.x - x) < 0.1f)
                    return fence;

            throw std::out_of_range("No fence here");
        }

        static bool IsPostLoose(const Fence& fence)
        {
            return std::ranges::any_of(fence.pieces,
                                       [](const Fence::Piece& piece) { return piece.shape.isPost && piece.isLoose; });
        }

        static auto CountLooseBoards(const Fence& fence)
        {
            return std::ranges::count_if(fence.pieces,
                                         [](const Fence::Piece& piece) { return !piece.shape.isPost && piece.isLoose; });
        }

        entt::registry m_registry;
        Physics::PhysicsWorld m_physics;
        World::GroundMap m_ground{glm::vec2(64.0f)};
        Core::RandomGenerator m_random;
        FlyingDebris m_debris;
        entt::entity m_tank = entt::null;
    };

    constexpr glm::vec2 Up(0.0f, 1.0f);
    constexpr glm::vec2 Stop(0.0f, 0.0f);

    TEST_F(FencesTests, SectionHasAPostAndTwoRailsOfTwoHalves)
    {
        EXPECT_EQ(GetFence(-2.0f).pieces.size(), 5);
        EXPECT_EQ(std::ranges::count_if(GetFence(-2.0f).pieces, [](const Fence::Piece& piece) { return piece.shape.isPost; }),
                  1);
    }

    TEST_F(FencesTests, StandsUntilTheHullTouchesIt)
    {
        Drive(Up, 0.5f);

        EXPECT_EQ(CountLooseBoards(GetFence(-2.0f)), 0);
        EXPECT_EQ(m_debris.GetCount(), 0);
    }

    TEST_F(FencesTests, TankBreaksOnlyWhatItTouches)
    {
        Drive(Up, 4.0f);

        EXPECT_LT(m_registry.get<World::Placement>(m_tank).position.z, -FenceDistance - 2.0f); // It did not stop
        EXPECT_GT(m_debris.GetCount(), 0);

        // The hull was at the sections around -2 and 0 and at the post between them. The post at -3 still holds the next
        // section, the one at 1 stands alone.
        EXPECT_EQ(CountLooseBoards(GetFence(-2.0f)), 4);
        EXPECT_EQ(CountLooseBoards(GetFence(0.0f)), 4);
        EXPECT_TRUE(IsPostLoose(GetFence(0.0f)));
        EXPECT_FALSE(IsPostLoose(GetFence(-2.0f)));
        EXPECT_EQ(CountLooseBoards(GetFence(-4.0f)), 0);
        EXPECT_FALSE(IsPostLoose(GetFence(1.0f)));
    }

    TEST_F(FencesTests, PiecesLieStillNearTheFence)
    {
        Drive(Up, 3.0f);
        Drive(Stop, 6.0f);

        for (const float x : {-2.0f, 0.0f})
            for (const Fence::Piece& piece : GetFence(x).pieces)
            {
                if (!piece.isLoose)
                    continue;

                EXPECT_TRUE(piece.motion.isResting);
                EXPECT_LT(piece.motion.position.y, 0.6f);
                EXPECT_LT(glm::distance(piece.motion.position, glm::vec3(x, 0.0f, -FenceDistance)), 10.0f);
            }
    }

    TEST_F(FencesTests, PiecesDoNotFlyIntoAWall)
    {
        constexpr float WallFront = -FenceDistance - 2.0f;
        m_physics.AddObstacle(
            Physics::Box{.position = glm::vec3(0.0f, 0.0f, WallFront - 2.0f), .size = glm::vec2(30.0f, 4.0f)});
        Drive(Up, 6.0f);

        for (const float x : {-2.0f, 0.0f})
            for (const Fence::Piece& piece : GetFence(x).pieces)
                if (piece.isLoose)
                    EXPECT_GT(piece.motion.position.z, WallFront);
    }

    TEST_F(FencesTests, PoseLeavesStandingPiecesAndMovesLooseOnes)
    {
        Drive(Up, 4.0f);
        PoseFences(m_registry, 1.0f);

        for (const auto [entity, fence, pose, placement] :
             m_registry.view<const Fence, const World::Pose, const World::Placement>().each())
        {
            ASSERT_EQ(pose.nodeTransforms.size(), fence.pieces.size());
            for (std::size_t index = 0; index < fence.pieces.size(); ++index)
            {
                // The rows of this fence are not turned, so the model only has to be moved.
                const Fence::Piece& piece = fence.pieces[index];
                const glm::vec3 seen =
                    placement.position + glm::vec3(pose.nodeTransforms[index] * glm::vec4(piece.shape.middle, 1.0f));
                const glm::vec3 expected = piece.isLoose ? piece.motion.position : placement.position + piece.shape.middle;
                EXPECT_LT(glm::distance(seen, expected), 0.001f);
            }
        }
    }

    TEST_F(FencesTests, ResetMakesThemWhole)
    {
        Drive(Up, 4.0f);
        ResetFences(m_registry);

        EXPECT_EQ(CountLooseBoards(GetFence(-2.0f)), 0);
        EXPECT_FALSE(IsPostLoose(GetFence(0.0f)));
        EXPECT_TRUE(m_registry.view<World::Pose>().empty());
    }
}
