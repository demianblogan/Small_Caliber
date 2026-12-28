#include "Gameplay/TankRig.h"
#include "Gameplay/TrackPrints.h"
#include "World/Components.h"

#include <glm/geometric.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <gtest/gtest.h>

#include <cmath>
#include <numbers>
#include <vector>

namespace SmallCaliber::Gameplay
{
    // A tank at the origin that points up on the screen, with tracks 1 m from its middle.
    class TrackPrintsTests : public testing::Test
    {
    protected:
        TrackPrintsTests()
        {
            TankRig rig;
            rig.tracks[LeftSide].contact = TankRig::Contact{.middle = {-1.0f, 0.5f}, .size = {0.4f, 2.0f}};
            rig.tracks[RightSide].contact = TankRig::Contact{.middle = {1.0f, 0.5f}, .size = {0.4f, 2.0f}};

            m_tank = m_registry.create();
            m_registry.emplace<TankRig>(m_tank, rig);
            m_registry.emplace<TankTracks>(m_tank);
            m_registry.emplace<World::Placement>(m_tank);
            m_registry.emplace<World::PreviousPlacement>(m_tank);
        }

        // Straight on by this way in one tick.
        std::vector<Renderer::TrackPrint> Drive(float way, float heading = 0.0f)
        {
            auto& placement = m_registry.get<World::Placement>(m_tank);
            m_registry.replace<World::PreviousPlacement>(
                m_tank, World::PreviousPlacement{.position = placement.position, .heading = placement.heading});
            placement.heading = heading;
            placement.position += glm::vec3(-std::sin(heading), 0.0f, -std::cos(heading)) * way;

            auto& tracks = m_registry.get<TankTracks>(m_tank);
            tracks.previousDistances = tracks.distances;
            for (float& distance : tracks.distances)
                distance += way;

            std::vector<Renderer::TrackPrint> prints;
            AddTrackPrints(m_registry, prints);

            return prints;
        }

        entt::registry m_registry;
        entt::entity m_tank = entt::null;
    };

    TEST_F(TrackPrintsTests, StandingTankLeavesNothingNew)
    {
        EXPECT_TRUE(Drive(0.0f).empty());
    }

    TEST_F(TrackPrintsTests, BothTracksPrintWhereTheyLie)
    {
        const std::vector<Renderer::TrackPrint> prints = Drive(3.0f);
        ASSERT_EQ(prints.size(), 2);

        // Up on the screen is -Z, and the tracks lie half a meter behind the middle.
        EXPECT_NEAR(glm::distance(prints[LeftSide].middle, glm::vec2(-1.0f, -2.5f)), 0.0f, 0.001f);
        EXPECT_NEAR(glm::distance(prints[RightSide].middle, glm::vec2(1.0f, -2.5f)), 0.0f, 0.001f);
        EXPECT_FLOAT_EQ(prints[LeftSide].halfWidth, 0.2f);
        EXPECT_FLOAT_EQ(prints[LeftSide].halfLength, 1.0f);
    }

    TEST_F(TrackPrintsTests, PrintsTurnWithTheTank)
    {
        // To the left: the left track is now below on the screen.
        const std::vector<Renderer::TrackPrint> prints = Drive(3.0f, std::numbers::pi_v<float> / 2.0f);
        ASSERT_EQ(prints.size(), 2);
        EXPECT_NEAR(glm::distance(prints[LeftSide].middle, glm::vec2(-2.5f, 1.0f)), 0.0f, 0.001f);
        EXPECT_NEAR(glm::distance(prints[RightSide].middle, glm::vec2(-2.5f, -1.0f)), 0.0f, 0.001f);
    }

    TEST_F(TrackPrintsTests, GrassFallsWhereTheTankDrives)
    {
        EXPECT_FLOAT_EQ(Drive(0.1f).front().direction, 1.0f);
        EXPECT_FLOAT_EQ(Drive(-0.1f).front().direction, -1.0f);
    }

    TEST_F(TrackPrintsTests, PatternLiesStillOnTheGround)
    {
        // The same point of the ground has the same place in the pattern after every tick.
        const auto findPlace = [](const Renderer::TrackPrint& print)
        { return print.distance + glm::dot(glm::vec2(-1.0f, -1.0f) - print.middle, print.forward); };

        const float first = findPlace(Drive(0.4f).front());
        EXPECT_NEAR(findPlace(Drive(0.13f).front()), first, 0.001f);
        EXPECT_NEAR(findPlace(Drive(-0.3f).front()), first, 0.001f);
    }
}
