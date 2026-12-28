#include "Gameplay/HullSway.h"

#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>

namespace SmallCaliber::Gameplay
{
    // A tank with tracks 1 m from its middle.
    class HullSwayTests : public testing::Test
    {
    protected:
        static constexpr float TickTime = 1.0f / 60.0f;

        HullSwayTests()
        {
            m_tank = m_registry.create();
            m_registry.emplace<TankTracks>(m_tank);
            m_registry.emplace<TankDrive>(m_tank);
            m_registry.emplace<HullSway>(m_tank);
        }

        void Drive(float leftSpeed, float rightSpeed, int tickCount)
        {
            for (int tick = 0; tick < tickCount; ++tick)
            {
                auto& tracks = m_registry.get<TankTracks>(m_tank);
                tracks.previousDistances = tracks.distances;
                tracks.distances[LeftSide] += leftSpeed * TickTime;
                tracks.distances[RightSide] += rightSpeed * TickTime;
                SwayHulls(m_registry, TickTime);
                m_largestPitch = std::max(m_largestPitch, std::abs(GetTilt().pitch));
            }
        }

        TankHandling& GetHandling()
        {
            return m_registry.get<TankDrive>(m_tank).handling;
        }

        const HullTilt& GetTilt() const
        {
            return m_registry.get<HullSway>(m_tank).tilt;
        }

        entt::registry m_registry;
        entt::entity m_tank = entt::null;
        float m_largestPitch = 0.0f;
    };

    TEST_F(HullSwayTests, HullOfAStandingTankIsStill)
    {
        Drive(0.0f, 0.0f, 60);

        EXPECT_FLOAT_EQ(GetTilt().pitch, 0.0f);
        EXPECT_FLOAT_EQ(GetTilt().roll, 0.0f);
    }

    TEST_F(HullSwayTests, FrontRisesAtTheStartAndNodsWhenBraking)
    {
        Drive(1.0f, 1.0f, 3);
        EXPECT_GT(GetTilt().pitch, 0.0f);

        Drive(1.0f, 1.0f, 180);
        Drive(0.0f, 0.0f, 3);
        EXPECT_LT(GetTilt().pitch, 0.0f);
    }

    TEST_F(HullSwayTests, HullComesToRestAtASteadySpeed)
    {
        Drive(8.0f, 8.0f, 180);

        EXPECT_NEAR(GetTilt().pitch, 0.0f, 0.0005f);
    }

    TEST_F(HullSwayTests, HullLeansOutOfATurn)
    {
        // Counter-clockwise: the right track runs faster, and the right side goes down.
        Drive(5.0f, 8.0f, 60);
        EXPECT_LT(GetTilt().roll, -0.001f);

        Drive(8.0f, 5.0f, 60);
        EXPECT_GT(GetTilt().roll, 0.001f);
    }

    TEST_F(HullSwayTests, SwayingCanBeTurnedOff)
    {
        GetHandling().pitchSway = 0.0f;
        GetHandling().rollSway = 0.0f;
        Drive(3.0f, 8.0f, 30);

        EXPECT_FLOAT_EQ(GetTilt().pitch, 0.0f);
        EXPECT_FLOAT_EQ(GetTilt().roll, 0.0f);
    }

    TEST_F(HullSwayTests, StrongestAndFastestSwayingComesToRest)
    {
        // The highest values of the sliders.
        GetHandling().pitchSway = 3.0f;
        GetHandling().swayFrequency = 4.0f;
        GetHandling().swayDamping = 1.0f;
        Drive(8.0f, 8.0f, 180);

        EXPECT_LT(m_largestPitch, 0.35f);
        EXPECT_NEAR(GetTilt().pitch, 0.0f, 0.0005f);
    }

    TEST_F(HullSwayTests, WallDoesNotThrowTheHullOver)
    {
        Drive(8.0f, 8.0f, 180);
        m_largestPitch = 0.0f;
        Drive(0.0f, 0.0f, 60);

        EXPECT_GT(m_largestPitch, 0.001f);
        EXPECT_LT(m_largestPitch, 0.05f);
    }
}
