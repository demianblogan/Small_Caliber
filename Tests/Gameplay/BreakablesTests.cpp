#include "Gameplay/Breakables.h"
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
#include <array>
#include <cmath>
#include <cstddef>
#include <filesystem>
#include <format>
#include <optional>
#include <stdexcept>
#include <utility>
#include <vector>

namespace SmallCaliber::Gameplay
{
    // A tank drives from the middle of the world towards -Z, where a fence of three sections crosses its way.
    class BreakableFenceTests : public testing::Test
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
                models.breakableParts[std::to_underlying(kind)] = FindBreakableParts(*model);
            }

            // Posts at -5, -3, -1 and 1; the hull is 2.4 m wide and reaches from -2.2 to 0.2.
            std::vector<PropPlace> places;
            AddFence(FenceRow{.section = PropKind::RailFence, .x = -5.0f, .z = -FenceDistance, .sectionCount = 3}, places);
            AddProps(m_registry, m_physics, models, places, World::GroundMap(glm::vec2(8.0f)));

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
                BreakThings(m_registry, m_physics, m_ground, TickTime, m_random, m_debris);
            }
        }

        // The entity whose middle is at this place.
        const Breakable& GetFence(float x) const
        {
            for (const auto [entity, fence, placement] : m_registry.view<const Breakable, const World::Placement>().each())
                if (std::abs(placement.position.x - x) < 0.1f)
                    return fence;

            throw std::out_of_range("No fence here");
        }

        static bool IsPostLoose(const Breakable& fence)
        {
            return std::ranges::any_of(fence.pieces, [](const Breakable::Piece& piece)
                                       { return piece.part.kind == BreakablePart::Kind::Separate && piece.isLoose; });
        }

        static auto CountLooseBoards(const Breakable& fence)
        {
            return std::ranges::count_if(fence.pieces, [](const Breakable::Piece& piece)
                                         { return piece.part.kind == BreakablePart::Kind::Board && piece.isLoose; });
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

    TEST_F(BreakableFenceTests, SectionHasAPostAndTwoRailsOfTwoHalves)
    {
        EXPECT_EQ(GetFence(-2.0f).pieces.size(), 5);
        EXPECT_EQ(std::ranges::count_if(GetFence(-2.0f).pieces, [](const Breakable::Piece& piece)
                                        { return piece.part.kind == BreakablePart::Kind::Separate; }),
                  1);
    }

    TEST_F(BreakableFenceTests, StandsUntilTheHullTouchesIt)
    {
        Drive(Up, 0.5f);

        EXPECT_EQ(CountLooseBoards(GetFence(-2.0f)), 0);
        EXPECT_EQ(m_debris.GetCount(), 0);
    }

    TEST_F(BreakableFenceTests, TankBreaksOnlyWhatItTouches)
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

    TEST_F(BreakableFenceTests, PiecesLieStillNearTheFence)
    {
        Drive(Up, 3.0f);
        Drive(Stop, 6.0f);

        for (const float x : {-2.0f, 0.0f})
            for (const Breakable::Piece& piece : GetFence(x).pieces)
            {
                if (!piece.isLoose)
                    continue;

                EXPECT_TRUE(piece.motion.isResting);
                EXPECT_LT(piece.motion.position.y, 0.6f);
                EXPECT_LT(glm::distance(piece.motion.position, glm::vec3(x, 0.0f, -FenceDistance)), 10.0f);
            }
    }

    TEST_F(BreakableFenceTests, PiecesDoNotFlyIntoAWall)
    {
        constexpr float WallFront = -FenceDistance - 2.0f;
        m_physics.AddObstacle(
            Physics::Box{.position = glm::vec3(0.0f, 0.0f, WallFront - 2.0f), .size = glm::vec2(30.0f, 4.0f)});
        Drive(Up, 6.0f);

        for (const float x : {-2.0f, 0.0f})
            for (const Breakable::Piece& piece : GetFence(x).pieces)
                if (piece.isLoose)
                    EXPECT_GT(piece.motion.position.z, WallFront);
    }

    TEST_F(BreakableFenceTests, PoseLeavesStandingPiecesAndMovesLooseOnes)
    {
        Drive(Up, 4.0f);
        PoseBreakables(m_registry, 1.0f);

        for (const auto [entity, fence, pose, placement] :
             m_registry.view<const Breakable, const World::Pose, const World::Placement>().each())
        {
            ASSERT_EQ(pose.nodeTransforms.size(), fence.pieces.size());
            for (std::size_t index = 0; index < fence.pieces.size(); ++index)
            {
                // The rows of this fence are not turned, so the model only has to be moved.
                const Breakable::Piece& piece = fence.pieces[index];
                const glm::vec3 seen =
                    placement.position + glm::vec3(pose.nodeTransforms[index] * glm::vec4(piece.part.middle, 1.0f));
                const glm::vec3 expected = piece.isLoose ? piece.motion.position : placement.position + piece.part.middle;
                EXPECT_LT(glm::distance(seen, expected), 0.001f);
            }
        }
    }

    TEST_F(BreakableFenceTests, ResetMakesThemWhole)
    {
        Drive(Up, 4.0f);
        ResetBreakables(m_registry, m_physics);

        EXPECT_EQ(CountLooseBoards(GetFence(-2.0f)), 0);
        EXPECT_FALSE(IsPostLoose(GetFence(0.0f)));
        EXPECT_TRUE(m_registry.view<World::Pose>().empty());
    }

    // A tank drives from the middle of the world over a single thing on bare earth.
    class BreakablePropTests : public testing::Test
    {
    protected:
        static constexpr float Distance = 8.0f;

        static constexpr float TickTime = 1.0f / 60.0f;

        // Without a tank.
        entt::entity AddThing(PropKind kind, float x = 0.0f, float scale = 1.0f, float z = -Distance)
        {
            constexpr std::array Earth{glm::vec2(0.0f, 20.0f), glm::vec2(0.0f, -30.0f)};

            const auto model = Renderer::LoadModel(std::filesystem::path(ASSETS_DIRECTORY) / "Models" /
                                                   std::format("{}.glb", PropNames[std::to_underlying(kind)]));
            if (!model.has_value())
                throw std::runtime_error(model.error());

            PropModels models;
            models.breakableParts[std::to_underlying(kind)] = FindBreakableParts(*model);
            const std::array places{PropPlace{.kind = kind, .x = x, .z = z, .scale = scale}};
            m_ground.PaintRoad(Earth, 40.0f, false);

            return AddProps(m_registry, m_physics, models, places, World::GroundMap(glm::vec2(8.0f))).front();
        }

        // From the middle of the world towards -Z. Returns what the shell has hit, if it was not the ground.
        std::optional<Physics::Hit> Shoot(float height = 1.46f)
        {
            const glm::vec3 direction(0.0f, 0.0f, -1.0f);
            const std::optional<Physics::Hit> found =
                m_physics.FindHit(glm::vec3(0.0f), direction * 20.0f, Physics::BodyHandle{});
            if (found.has_value())
                HitThings(m_registry, m_physics,
                          ShellHit{.position = found->position + glm::vec3(0.0f, height, 0.0f),
                                   .direction = direction,
                                   .side = found->side,
                                   .body = found->body},
                          m_random, m_debris);

            return found;
        }

        // A bale that rolls towards -Z from here.
        RollingBale& AddRollingBale(float speed, float z = -Distance)
        {
            Breakable& thing = m_registry.get<Breakable>(AddThing(PropKind::HayBale, 0.0f, 1.0f, z));
            HitThings(m_registry, m_physics, ShellHit{.position = glm::vec3(0.0f, 0.0f, z + 1.9f)}, m_random, m_debris);
            RollingBale& bale = thing.pieces.front().bale;
            bale.velocity = glm::vec2(0.0f, -speed);

            return bale;
        }

        void Wait(float seconds)
        {
            for (float time = 0.0f; time < seconds; time += TickTime)
                BreakThings(m_registry, m_physics, m_ground, TickTime, m_random, m_debris);
            PoseBreakables(m_registry, 1.0f);
        }

        Breakable& Crush(PropKind kind, float seconds, float x = 0.0f, float scale = 1.0f)
        {
            constexpr glm::vec2 HullSize(2.4f, 3.8f);

            AddThing(kind, x, scale);
            const entt::entity tank = m_registry.create();
            m_registry.emplace<World::Placement>(tank);
            m_registry.emplace<TankDrive>(tank).moveDirection = Up;
            m_registry.emplace<TankRig>(tank, TankRig{.hullSize = HullSize});
            m_registry.emplace<Physics::BodyHandle>(tank, m_physics.AddMovingBox(Physics::Box{.size = HullSize}));
            for (float time = 0.0f; time < seconds; time += TickTime)
            {
                DriveTanks(m_registry, m_physics, TickTime);
                m_physics.Step(TickTime);
                MoveTanks(m_registry, m_physics, TickTime);
                BreakThings(m_registry, m_physics, m_ground, TickTime, m_random, m_debris);
            }
            PoseBreakables(m_registry, 1.0f);

            return m_registry.get<Breakable>(m_registry.view<Breakable>().front());
        }

        // From the lowest to the highest point of all loose parts, as they are drawn.
        glm::vec2 FindHeights()
        {
            const entt::entity entity = m_registry.view<Breakable>().front();
            const Breakable& thing = m_registry.get<Breakable>(entity);
            const World::Pose& pose = m_registry.get<World::Pose>(entity);
            const float scale = m_registry.get<World::Placement>(entity).scale.y;
            glm::vec2 heights(100.0f, -100.0f);
            for (std::size_t index = 0; index < thing.pieces.size(); ++index)
                for (int corner = 0; corner < 8; ++corner)
                {
                    const BreakablePart& part = thing.pieces[index].part;
                    const glm::vec3 signs((corner & 1) * 2 - 1, (corner & 2) - 1, (corner & 4) / 2 - 1);
                    const float height =
                        (pose.nodeTransforms[index] * glm::vec4(part.middle + part.halfSize * signs, 1.0f)).y * scale;
                    if (thing.pieces[index].isLoose)
                        heights = glm::vec2(std::min(heights.x, height), std::max(heights.y, height));
                }

            return heights;
        }

        entt::registry m_registry;
        Physics::PhysicsWorld m_physics;
        World::GroundMap m_ground{glm::vec2(128.0f)};
        Core::RandomGenerator m_random;
        FlyingDebris m_debris;
    };

    TEST_F(BreakablePropTests, CrateFallsApartIntoBoards)
    {
        const Breakable& crate = Crush(PropKind::Crate, 8.0f, 0.0f, 0.75f);

        EXPECT_GT(crate.pieces.size(), 20);
        for (const Breakable::Piece& piece : crate.pieces)
            EXPECT_TRUE(piece.isLoose && piece.motion.isResting);
        EXPECT_GT(m_debris.GetCount(), 20);
        EXPECT_GT(FindHeights().x, -0.1f);
        EXPECT_LT(FindHeights().y, 0.7f);
    }

    TEST_F(BreakablePropTests, BarrelInTheWayIsCrushedAndOneBesideItRollsAway)
    {
        const Breakable& barrel = Crush(PropKind::Barrel, 8.0f);
        EXPECT_TRUE(barrel.pieces.front().barrel.isCrushed);
        EXPECT_LT(FindHeights().y, 0.4f);

        m_registry.clear();
        const Breakable& other = Crush(PropKind::BlueBarrel, 8.0f, 1.3f);
        EXPECT_FALSE(other.pieces.front().barrel.isCrushed);
        EXPECT_GT(other.pieces.front().state.position.x, 2.0f);
        EXPECT_GT(FindHeights().y, 0.4f);
    }

    TEST_F(BreakablePropTests, TentIsPressedFlat)
    {
        Crush(PropKind::RidgeTent, 4.0f);
        EXPECT_LT(FindHeights().y, 0.4f);
    }

    TEST_F(BreakablePropTests, BaleRollsInFrontOfTheTank)
    {
        const RollingBale& bale = Crush(PropKind::HayBale, 4.0f).pieces.front().bale;
        const float tankZ = m_registry.get<World::Placement>(m_registry.view<TankDrive>().front()).position.z;

        EXPECT_FALSE(bale.isTorn);
        EXPECT_LT(tankZ, -Distance);
        EXPECT_LT(bale.position.z, tankZ - 1.9f - 0.5f); // Half of the hull and most of the radius
        EXPECT_GT(FindHeights().y, 1.4f);
        EXPECT_GT(m_debris.GetCount(), 50);

        // Shells meet it where it is now.
        const std::optional<Physics::Hit> hit =
            m_physics.FindHit(bale.position + glm::vec3(4.0f, 0.0f, 0.0f), bale.position, Physics::BodyHandle{});
        ASSERT_TRUE(hit.has_value());
        EXPECT_NEAR(hit->position.x, bale.position.x + 0.8f, 0.2f);
    }

    // The axis of the bale is that of X, so it rolls straight on.
    TEST_F(BreakablePropTests, FastBaleBreaksAFenceAndASlowOneStops)
    {
        for (const float speed : {3.0f, 0.38f})
        {
            const entt::entity fence = AddThing(PropKind::RailFence, 0.0f, 1.0f, -Distance - 0.90f);
            const RollingBale& bale = AddRollingBale(speed);
            Wait(5.0f);

            const bool isFast = speed > 1.0f;
            EXPECT_EQ(IsBroken(m_registry.get<Breakable>(fence)), isFast);
            EXPECT_EQ(bale.position.z < -Distance - 0.90f, isFast);
            EXPECT_TRUE(bale.isResting);
            m_registry.clear();
        }
    }

    TEST_F(BreakablePropTests, BalePushesAnotherOne)
    {
        const float otherZ = -Distance - 2.5f;
        const RollingBale& bale = AddRollingBale(4.0f);
        const entt::entity other = AddThing(PropKind::HayBale, 0.0f, 1.0f, otherZ);
        Wait(6.0f);

        const RollingBale& pushed = m_registry.get<Breakable>(other).pieces.front().bale;
        EXPECT_LT(pushed.position.z, otherZ - 0.5f);
        EXPECT_GT(bale.position.z - pushed.position.z, 1.3f); // About two times the radius
        EXPECT_FALSE(bale.isTorn || pushed.isTorn);
    }

    TEST_F(BreakablePropTests, WallStopsABaleThatMeetsItWithItsEnd)
    {
        m_physics.AddObstacle(
            Physics::Box{.position = glm::vec3(1.0f, 0.0f, -Distance - 3.0f), .size = glm::vec2(1.0f, 1.0f)});
        const RollingBale& bale = AddRollingBale(4.0f);
        Wait(5.0f);

        EXPECT_GT(bale.position.z, -Distance - 2.0f);
    }

    TEST_F(BreakablePropTests, ShellTearsABale)
    {
        AddThing(PropKind::HayBale);
        ASSERT_TRUE(Shoot().has_value());
        Wait(2.0f);

        EXPECT_LT(FindHeights().y, 1.2f);
        EXPECT_FALSE(Shoot().has_value());

        ResetBreakables(m_registry, m_physics);
        EXPECT_TRUE(Shoot().has_value());
    }

    TEST_F(BreakablePropTests, OneShellBreaksLightThings)
    {
        for (const PropKind kind : {PropKind::Crate, PropKind::Barrel, PropKind::RidgeTent, PropKind::RailFence,
                                    PropKind::HayCart, PropKind::Lookout, PropKind::SawShed, PropKind::SawBench})
        {
            const entt::entity thing = AddThing(kind);
            ASSERT_TRUE(Shoot().has_value()) << PropNames[std::to_underlying(kind)];
            EXPECT_TRUE(IsBroken(m_registry.get<Breakable>(thing))) << PropNames[std::to_underlying(kind)];
            EXPECT_FALSE(Shoot().has_value()) << PropNames[std::to_underlying(kind)];

            Wait(8.0f);
            EXPECT_GT(FindHeights().x, -0.2f) << PropNames[std::to_underlying(kind)];
            m_registry.clear();
        }
    }

    TEST_F(BreakablePropTests, ShellsFlyOverWhatIsLowAndThroughReeds)
    {
        for (const PropKind kind : {PropKind::Campfire, PropKind::Mushrooms, PropKind::Reeds})
            AddThing(kind);

        EXPECT_FALSE(Shoot().has_value());
    }

    TEST_F(BreakablePropTests, ExplosionBreaksOnlyWhatIsNear)
    {
        const entt::entity thing = AddThing(PropKind::Crate);
        const auto explode = [&](float distance)
        {
            HitThings(m_registry, m_physics, ShellHit{.position = glm::vec3(distance, 0.0f, -Distance)}, m_random, m_debris);

            return IsBroken(m_registry.get<Breakable>(thing));
        };

        EXPECT_FALSE(explode(2.5f));
        EXPECT_TRUE(explode(1.4f));
    }

    TEST_F(BreakablePropTests, SecondShellOpensABarrier)
    {
        for (const PropKind kind :
             {PropKind::LogPile, PropKind::ThickLogs, PropKind::SandbagWall, PropKind::SandbagArc, PropKind::PlankStack})
        {
            const entt::entity barrier = AddThing(kind);
            const Breakable& thing = m_registry.get<Breakable>(barrier);

            ASSERT_TRUE(Shoot().has_value());
            EXPECT_FALSE(IsBroken(thing));
            EXPECT_EQ(std::ranges::count_if(thing.pieces, &Breakable::Piece::isLoose), 1);
            ASSERT_TRUE(Shoot().has_value());
            EXPECT_TRUE(IsBroken(thing));
            EXPECT_TRUE(std::ranges::all_of(thing.pieces, &Breakable::Piece::isLoose));
            EXPECT_FALSE(Shoot().has_value());

            // Now a tank gets through. Everything lies on the ground.
            EXPECT_FALSE(m_physics.FindObstacle(glm::vec3(0.0f), glm::vec3(0.0f, 0.0f, -20.0f)).has_value());
            Wait(8.0f);
            for (const Breakable::Piece& piece : thing.pieces)
                EXPECT_TRUE(piece.motion.isResting) << PropNames[std::to_underlying(kind)];
            EXPECT_GT(FindHeights().x, -0.15f);
            EXPECT_LT(FindHeights().y, 1.3f);

            ResetBreakables(m_registry, m_physics);
            EXPECT_TRUE(m_physics.FindObstacle(glm::vec3(0.0f), glm::vec3(0.0f, 0.0f, -20.0f)).has_value());
            m_registry.clear();
            m_physics = Physics::PhysicsWorld();
        }
    }

    TEST_F(BreakablePropTests, LogCartStopsATankUntilOneShellHitsIt)
    {
        EXPECT_FALSE(std::ranges::any_of(Crush(PropKind::LogCart, 4.0f).pieces, &Breakable::Piece::isLoose));

        // Without the tank, which would be in the way of the shell.
        m_registry.clear();
        m_physics = Physics::PhysicsWorld();
        const entt::entity cart = AddThing(PropKind::LogCart);
        ASSERT_TRUE(Shoot().has_value());
        EXPECT_TRUE(std::ranges::all_of(m_registry.get<Breakable>(cart).pieces, &Breakable::Piece::isLoose));
        EXPECT_FALSE(m_physics.FindObstacle(glm::vec3(0.0f), glm::vec3(0.0f, 0.0f, -20.0f)).has_value());
    }

    TEST_F(BreakablePropTests, TankDoesNotBreakABarrier)
    {
        const Breakable& barrier = Crush(PropKind::LogPile, 4.0f);

        EXPECT_FALSE(std::ranges::any_of(barrier.pieces, &Breakable::Piece::isLoose));
    }

    TEST_F(BreakablePropTests, ThingsOfACampFallDown)
    {
        for (const auto& [kind, height] : {std::pair{PropKind::CamouflageNet, 1.0f}, std::pair{PropKind::Lookout, 1.6f},
                                           std::pair{PropKind::AmmoBoxes, 1.0f}, std::pair{PropKind::RadioTable, 1.0f}})
        {
            for (const Breakable::Piece& piece : Crush(kind, 8.0f).pieces)
                EXPECT_TRUE(piece.isLoose) << PropNames[std::to_underlying(kind)];
            EXPECT_LT(FindHeights().y, height) << PropNames[std::to_underlying(kind)];
            m_registry.clear();
        }
    }

    TEST_F(BreakablePropTests, OnlyTheMushroomsUnderTheTankFall)
    {
        // The hull reaches 1.2 m to the side.
        const Breakable& mushrooms = Crush(PropKind::Mushrooms, 4.0f, 1.3f);
        const auto count = std::ranges::count_if(mushrooms.pieces, &Breakable::Piece::isLoose);

        EXPECT_GT(count, 0);
        EXPECT_LT(count, std::ssize(mushrooms.pieces));
    }

    TEST_F(BreakablePropTests, SignpostFallsWithItsBoards)
    {
        for (const Breakable::Piece& piece : Crush(PropKind::Signpost, 8.0f).pieces)
            EXPECT_TRUE(piece.isLoose);
        EXPECT_LT(FindHeights().y, 0.7f);
    }

    TEST_F(BreakablePropTests, CampfireLosesItsWoodButNotItsAsh)
    {
        const Breakable& fire = Crush(PropKind::Campfire, 6.0f);

        EXPECT_TRUE(IsBroken(fire));
        EXPECT_EQ(std::ranges::count_if(fire.pieces, [](const Breakable::Piece& piece)
                                        { return piece.part.kind == BreakablePart::Kind::Fixed && !piece.isLoose; }),
                  1);
        EXPECT_GT(std::ranges::count_if(fire.pieces, [](const Breakable::Piece& piece)
                                        { return piece.part.kind == BreakablePart::Kind::Separate && piece.isLoose; }),
                  5);
    }
}
