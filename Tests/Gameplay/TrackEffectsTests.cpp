#include "Gameplay/TankDriving.h"
#include "Gameplay/TankRig.h"
#include "Gameplay/TrackEffects.h"
#include "World/Components.h"

#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <gtest/gtest.h>

#include <algorithm>
#include <cstddef>
#include <vector>

namespace SmallCaliber::Gameplay
{
    namespace
    {
        constexpr float TickTime = 1.0f / 60.0f;

        // Sand lies around the first place, at the other one there is only meadow.
        constexpr glm::vec3 SandPlace(0.0f);
        constexpr glm::vec3 MeadowPlace(40.0f, 0.0f, 0.0f);
    }

    // A tank that points up on the screen, with tracks 1 m from its middle. They lie on the ground on 3 m and reach farther.
    class TrackEffectsTests : public testing::Test
    {
    protected:
        TrackEffectsTests()
        {
            m_ground.PaintSand(glm::vec2(0.0f), glm::vec2(15.0f), 0.0f);

            TankRig rig;
            for (const std::size_t side : {LeftSide, RightSide})
                rig.tracks[side] = TankRig::Track{
                    .contact = {.middle = {side == LeftSide ? -1.0f : 1.0f, 0.0f}, .size = {0.4f, 3.0f}},
                    .front = -1.9f,
                    .rear = 1.8f,
                };

            m_tank = m_registry.create();
            m_registry.emplace<TankRig>(m_tank, rig);
            m_registry.emplace<TankTracks>(m_tank);
            m_registry.emplace<TankDrive>(m_tank);
            m_registry.emplace<TrackEffects>(m_tank);
            m_registry.emplace<World::Placement>(m_tank);
        }

        // Runs the tracks for a second at these speeds. The tank itself stays where it is, so that all dust rises at the same
        // places. Returns how many puffs have come.
        std::size_t RunTracks(const glm::vec3& place, float leftSpeed, float rightSpeed)
        {
            m_puffs.Clear();
            m_debris.Clear();
            m_registry.replace<TrackEffects>(m_tank);
            m_registry.get<World::Placement>(m_tank).position = place;

            for (int tick = 0; tick < 60; ++tick)
            {
                auto& tracks = m_registry.get<TankTracks>(m_tank);
                tracks.previousDistances = tracks.distances;
                tracks.distances[LeftSide] += leftSpeed * TickTime;
                tracks.distances[RightSide] += rightSpeed * TickTime;
                AddTrackEffects(m_registry, m_ground, TickTime, m_random, m_puffs, m_debris);
            }

            return m_puffs.GetCount();
        }

        std::vector<Renderer::Puff> GetPuffs() const
        {
            std::vector<Renderer::Puff> puffs;
            m_puffs.Collect(glm::vec3(0.0f, 1.0f, 0.0f), 1.0f, puffs);

            return puffs;
        }

        std::ptrdiff_t CountPieces(Renderer::DebrisPiece::Kind kind) const
        {
            std::vector<Renderer::DebrisPiece> pieces;
            m_debris.Collect(1.0f, pieces);

            return std::ranges::count(pieces, kind, &Renderer::DebrisPiece::kind);
        }

        World::GroundMap m_ground{glm::vec2(100.0f, 60.0f)};
        entt::registry m_registry;
        entt::entity m_tank = entt::null;
        Core::RandomGenerator m_random;
        PuffCloud m_puffs;
        FlyingDebris m_debris;
    };

    TEST_F(TrackEffectsTests, StandingTankMakesNoDust)
    {
        EXPECT_EQ(RunTracks(SandPlace, 0.0f, 0.0f), 0);
    }

    TEST_F(TrackEffectsTests, FastTankMakesMuchMoreDustThanASlowOne)
    {
        const std::size_t slow = RunTracks(SandPlace, 1.0f, 1.0f);
        const std::size_t fast = RunTracks(SandPlace, 8.0f, 8.0f);

        EXPECT_GT(fast, slow * 4);
    }

    TEST_F(TrackEffectsTests, MeadowGivesHardlyAnyDust)
    {
        const std::size_t sand = RunTracks(SandPlace, 8.0f, 8.0f);
        const std::size_t meadow = RunTracks(MeadowPlace, 8.0f, 8.0f);

        EXPECT_GT(meadow, 0);
        EXPECT_GT(sand, meadow * 5);
    }

    TEST_F(TrackEffectsTests, TurningDigsIntoTheGround)
    {
        // The same speed of the tracks, once straight on and once in place.
        const std::size_t straight = RunTracks(SandPlace, 2.0f, 2.0f);
        const std::size_t turning = RunTracks(SandPlace, -2.0f, 2.0f);

        EXPECT_GT(turning, straight);
    }

    TEST_F(TrackEffectsTests, DustRisesAtTheEndThatTheTracksLeaveBehind)
    {
        constexpr float Spread = 0.25f;

        // Backwards is +Z.
        RunTracks(SandPlace, 8.0f, 8.0f);
        for (const Renderer::Puff& puff : GetPuffs())
        {
            EXPECT_NEAR(puff.position.z, 1.8f, Spread);
            EXPECT_NEAR(glm::abs(puff.position.x), 1.0f, Spread);
        }

        RunTracks(SandPlace, -5.0f, -5.0f);
        for (const Renderer::Puff& puff : GetPuffs())
            EXPECT_NEAR(puff.position.z, -1.9f, Spread);
    }

    // Whoever presses the key again and again accelerates all the time, but gets nowhere.
    TEST_F(TrackEffectsTests, ManyShortStartsThrowUpLittle)
    {
        const TankHandling handling;
        const auto drive = [&](int ticksOfPressing, int ticksOfPause)
        {
            m_registry.replace<TrackEffects>(m_tank);
            m_debris.Clear();
            m_registry.get<World::Placement>(m_tank).position = MeadowPlace;
            float speed = 0.0f;
            for (int tick = 0; tick < 60; ++tick)
            {
                const bool isPressed = tick % (ticksOfPressing + ticksOfPause) < ticksOfPressing;
                speed = std::clamp(speed + (isPressed ? handling.acceleration : -handling.braking) * TickTime, 0.0f,
                                   handling.maxSpeed);
                auto& tracks = m_registry.get<TankTracks>(m_tank);
                tracks.previousDistances = tracks.distances;
                for (float& distance : tracks.distances)
                    distance += speed * TickTime;
                AddTrackEffects(m_registry, m_ground, TickTime, m_random, m_puffs, m_debris);
            }

            return m_debris.GetCount();
        };

        const std::size_t whole = drive(60, 0);
        EXPECT_GT(whole, 30u);
        EXPECT_LT(drive(5, 5) * 5, whole);
    }

    TEST_F(TrackEffectsTests, GrassIsTornOnlyOnTheMeadow)
    {
        RunTracks(SandPlace, 8.0f, 8.0f);
        EXPECT_EQ(CountPieces(Renderer::DebrisPiece::Kind::GrassShred), 0);

        RunTracks(MeadowPlace, 8.0f, 8.0f);
        EXPECT_GT(CountPieces(Renderer::DebrisPiece::Kind::GrassShred), 0);
    }

    TEST_F(TrackEffectsTests, RootsHoldTheClodsBack)
    {
        RunTracks(SandPlace, 8.0f, 8.0f);
        const std::ptrdiff_t onSand = CountPieces(Renderer::DebrisPiece::Kind::Clod);
        RunTracks(MeadowPlace, 8.0f, 8.0f);
        const std::ptrdiff_t onMeadow = CountPieces(Renderer::DebrisPiece::Kind::Clod);

        EXPECT_GT(onMeadow, 0);
        EXPECT_GT(onSand, onMeadow);
    }

    TEST_F(TrackEffectsTests, StandingTankThrowsNothing)
    {
        RunTracks(MeadowPlace, 0.0f, 0.0f);

        EXPECT_EQ(m_debris.GetCount(), 0);
    }

    TEST_F(TrackEffectsTests, NothingFliesFromABridge)
    {
        m_ground.AddBridge(World::Bridge{.place = glm::vec2(SandPlace.x, SandPlace.z)});
        RunTracks(SandPlace, 8.0f, 8.0f);

        EXPECT_EQ(m_puffs.GetCount(), 0);
        EXPECT_EQ(m_debris.GetCount(), 0);
    }
}
