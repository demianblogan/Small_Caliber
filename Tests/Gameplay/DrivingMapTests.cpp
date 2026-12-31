#include "Gameplay/DrivingMap.h"
#include "Gameplay/DrivingObstacle.h"
#include "Gameplay/PlantMotion.h"

#include <gtest/gtest.h>

#include <vector>

namespace SmallCaliber::Gameplay
{
    // 40 x 30 m around the origin.
    class DrivingMapTests : public testing::Test
    {
    protected:
        [[nodiscard]] bool IsClosed(glm::vec2 place) const
        {
            return m_map.IsClosed(m_map.FindCell(place));
        }

        [[nodiscard]] float GetCost(glm::vec2 place) const
        {
            return m_map.GetCost(m_map.FindCell(place));
        }

        const std::vector<glm::vec2> m_border{{-20.0f, -15.0f}, {20.0f, -15.0f}, {20.0f, 15.0f}, {-20.0f, 15.0f}};
        DrivingMap m_map{m_border, {}};
    };

    TEST_F(DrivingMapTests, TankKeepsAwayFromTheBorder)
    {
        EXPECT_FALSE(IsClosed({0.0f, 0.0f}));
        EXPECT_TRUE(IsClosed({19.0f, 0.0f}));
        EXPECT_FALSE(IsClosed({18.0f, 0.0f}));

        // Beside it, it could not turn.
        EXPECT_GT(GetCost({18.0f, 0.0f}), 1.0f);
        EXPECT_FLOAT_EQ(GetCost({17.0f, 0.0f}), 1.0f);
        EXPECT_FALSE(m_map.IsOnMap(m_map.FindCell({21.0f, 0.0f})));
    }

    TEST_F(DrivingMapTests, OutsideOfASlantedBorderIsClosed)
    {
        const std::vector<glm::vec2> triangle{{0.0f, -15.0f}, {20.0f, 15.0f}, {-20.0f, 15.0f}};
        m_map = DrivingMap(triangle, {});

        EXPECT_TRUE(IsClosed({15.0f, -10.0f}));
        EXPECT_TRUE(IsClosed({-15.0f, -10.0f}));
        EXPECT_FALSE(IsClosed({0.0f, 5.0f}));
    }

    TEST_F(DrivingMapTests, DeepWaterIsClosed)
    {
        const std::vector<std::vector<glm::vec2>> water{{{-3.0f, -3.0f}, {3.0f, -3.0f}, {3.0f, 3.0f}, {-3.0f, 3.0f}}};
        m_map = DrivingMap(m_border, water);

        EXPECT_TRUE(IsClosed({0.0f, 0.0f}));
        EXPECT_TRUE(IsClosed({4.0f, 0.0f}));
        EXPECT_FALSE(IsClosed({4.7f, 0.0f}));
    }

    TEST_F(DrivingMapTests, ThingCanBeTakenAwayAgain)
    {
        const FootprintPart wall{.middle = {5.0f, 0.0f}, .size = {1.0f, 4.0f}};
        const FootprintPart rock{.middle = {5.0f, 1.0f}, .radius = 1.0f};
        m_map.Add(Hindrance::Closed, wall);
        m_map.Add(Hindrance::Closed, rock);
        EXPECT_TRUE(IsClosed({5.0f, 0.0f}));
        EXPECT_TRUE(IsClosed({6.7f, 0.0f}));

        m_map.Remove(Hindrance::Closed, wall);
        EXPECT_TRUE(IsClosed({5.0f, 0.0f})); // The rock is still there

        m_map.Remove(Hindrance::Closed, rock);
        EXPECT_FLOAT_EQ(GetCost({5.0f, 0.0f}), 1.0f);
    }

    TEST_F(DrivingMapTests, LightThingsAreOpenButExpensive)
    {
        m_map.Add(Hindrance::Bush, FootprintPart{.middle = {-5.0f, 0.0f}, .radius = 1.0f});
        m_map.Add(Hindrance::Light, FootprintPart{.middle = {0.0f, 0.0f}, .radius = 1.0f});
        m_map.Add(Hindrance::SmallTree, FootprintPart{.middle = {5.0f, 0.0f}, .radius = 0.2f});

        EXPECT_FALSE(IsClosed({0.0f, 0.0f}));
        EXPECT_LT(1.0f, GetCost({-5.0f, 0.0f}));
        EXPECT_LT(GetCost({-5.0f, 0.0f}), GetCost({0.0f, 0.0f}));
        EXPECT_LT(GetCost({0.0f, 0.0f}), GetCost({5.0f, 0.0f}));
    }

    TEST_F(DrivingMapTests, FelledTreeDisappearsAndComesBack)
    {
        entt::registry registry;
        const entt::entity tree = registry.create();
        Plant& plant = registry.emplace<Plant>(tree, Plant{.kind = PlantKind::Birch});
        registry.emplace<DrivingObstacle>(
            tree, DrivingObstacle{.hindrance = Hindrance::SmallTree, .shapes = {FootprintPart{.radius = 0.2f}}});

        UpdateDrivingMap(registry, m_map);
        UpdateDrivingMap(registry, m_map); // Nothing is added twice
        EXPECT_GT(GetCost({0.0f, 0.0f}), 1.0f);

        plant.isFelled = true;
        UpdateDrivingMap(registry, m_map);
        EXPECT_FLOAT_EQ(GetCost({0.0f, 0.0f}), 1.0f);

        plant.isFelled = false; // The level begins again
        UpdateDrivingMap(registry, m_map);
        EXPECT_GT(GetCost({0.0f, 0.0f}), 1.0f);
    }
}
