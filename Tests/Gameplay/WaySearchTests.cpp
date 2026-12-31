#include "Gameplay/WaySearch.h"

#include <glm/common.hpp>
#include <glm/geometric.hpp>
#include <gtest/gtest.h>

#include <vector>

namespace SmallCaliber::Gameplay
{
    // 60 x 60 m around the origin.
    class WaySearchTests : public testing::Test
    {
    protected:
        // Along Z from the lower to the upper border, with a hole.
        void AddWall(Hindrance hindrance, float gapStart, float gapEnd)
        {
            m_map.Add(hindrance, CreateWall(-30.0f, gapStart));
            m_map.Add(hindrance, CreateWall(gapEnd, 30.0f));
        }

        static FootprintPart CreateWall(float start, float end)
        {
            return FootprintPart{.middle = {0.0f, (start + end) * 0.5f}, .size = {0.5f, end - start}};
        }

        // Whether a tank can drive along the whole way.
        [[nodiscard]] bool IsOpen(const Way& way) const
        {
            for (std::size_t index = 1; index < way.points.size(); ++index)
                for (float share = 0.0f; share <= 1.0f; share += 0.01f)
                    if (m_map.IsClosed(m_map.FindCell(glm::mix(way.points[index - 1], way.points[index], share))))
                        return false;

            return true;
        }

        DrivingMap m_map{std::vector<glm::vec2>{{-30.0f, -30.0f}, {30.0f, -30.0f}, {30.0f, 30.0f}, {-30.0f, 30.0f}}, {}};
    };

    TEST_F(WaySearchTests, OpenGroundIsCrossedInAStraightLine)
    {
        const glm::vec2 start(-20.3f, 11.1f);
        const glm::vec2 goal(17.9f, -5.2f);
        const Way way = FindWay(m_map, start, goal);

        EXPECT_TRUE(way.isComplete);
        ASSERT_EQ(way.points.size(), 2u);
        EXPECT_EQ(way.points.front(), start);
        EXPECT_EQ(way.points.back(), goal);
        EXPECT_FLOAT_EQ(CalculateLength(way), glm::distance(start, goal));
    }

    TEST_F(WaySearchTests, WallIsPassedThroughItsHole)
    {
        AddWall(Hindrance::Closed, 15.0f, 20.0f);
        const Way way = FindWay(m_map, {-10.0f, 0.0f}, {10.0f, 0.0f});

        EXPECT_TRUE(way.isComplete);
        EXPECT_TRUE(IsOpen(way));
        EXPECT_GT(CalculateLength(way), 36.0f);
        EXPECT_LT(CalculateLength(way), 44.0f);
        EXPECT_LE(way.points.size(), 6u);
    }

    TEST_F(WaySearchTests, HoleMayBeTooNarrow)
    {
        AddWall(Hindrance::Closed, 15.0f, 17.0f);
        const Way way = FindWay(m_map, {-10.0f, 0.0f}, {10.0f, 0.0f});

        EXPECT_FALSE(way.isComplete);
        EXPECT_TRUE(IsOpen(way));
        ASSERT_FALSE(way.points.empty());
        EXPECT_NEAR(way.points.back().x, -1.75f, 0.6f); // As near as possible
        EXPECT_NEAR(way.points.back().y, 0.0f, 0.6f);
    }

    TEST_F(WaySearchTests, FenceIsCrushedOnlyIfTheDetourIsLong)
    {
        AddWall(Hindrance::Light, 4.0f, 10.0f);
        const Way around = FindWay(m_map, {-10.0f, 0.0f}, {10.0f, 0.0f});
        EXPECT_GT(CalculateLength(around), 21.0f);

        const Way through = FindWay(m_map, {-10.0f, -20.0f}, {10.0f, -20.0f});
        EXPECT_NEAR(CalculateLength(through), 20.0f, 0.5f);
    }

    TEST_F(WaySearchTests, WayOpensWhenAnObstacleIsGone)
    {
        const FootprintPart logs = CreateWall(10.0f, 20.0f);
        AddWall(Hindrance::Closed, 10.0f, 20.0f);
        m_map.Add(Hindrance::Closed, logs);
        EXPECT_FALSE(FindWay(m_map, {-10.0f, 0.0f}, {10.0f, 0.0f}).isComplete);

        m_map.Remove(Hindrance::Closed, logs);
        EXPECT_TRUE(FindWay(m_map, {-10.0f, 0.0f}, {10.0f, 0.0f}).isComplete);
    }

    TEST_F(WaySearchTests, TankAtAWallAndGoalInAWallAreNoProblem)
    {
        m_map.Add(Hindrance::Closed, CreateWall(-10.0f, 10.0f));
        const glm::vec2 start(-1.0f, 0.0f); // Closed: too near to the wall
        const Way way = FindWay(m_map, start, {0.0f, 9.5f});

        EXPECT_TRUE(way.isComplete);
        ASSERT_GE(way.points.size(), 2u);
        EXPECT_EQ(way.points.front(), start);
        EXPECT_LT(glm::distance(way.points.back(), glm::vec2(0.0f, 9.5f)), 3.0f);
        EXPECT_FALSE(m_map.IsClosed(m_map.FindCell(way.points.back())));
    }

    TEST_F(WaySearchTests, TankIsThereAlready)
    {
        const Way way = FindWay(m_map, {5.0f, 5.0f}, {5.1f, 5.1f});

        EXPECT_TRUE(way.isComplete);
        EXPECT_LT(CalculateLength(way), 0.5f);
        EXPECT_EQ(way.points.back(), glm::vec2(5.1f, 5.1f));
    }
}
