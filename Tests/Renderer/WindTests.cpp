#include "Renderer/Wind.h"

#include <glm/geometric.hpp>
#include <gtest/gtest.h>

namespace SmallCaliber::Renderer
{
    TEST(WindTests, StartsWithoutMovement)
    {
        const WindState start = CalculateWind(0.0);

        EXPECT_EQ(start.largeGusts, glm::vec2(0.0f));
        EXPECT_EQ(start.smallGusts, glm::vec2(0.0f));
    }

    TEST(WindTests, GustsMoveInOneDirection)
    {
        const WindState wind = CalculateWind(1.0);

        EXPECT_GT(wind.largeGusts.x, 0.0f);
        EXPECT_NEAR(wind.largeGusts.x * wind.smallGusts.y, wind.largeGusts.y * wind.smallGusts.x, 1e-6f);
    }

    TEST(WindTests, StaysExactInALongGame)
    {
        // Eight hours, and one frame more.
        const glm::vec2 way = CalculateWind(28800.0 + 1.0 / 60.0).largeGusts - CalculateWind(28800.0).largeGusts;
        const glm::vec2 firstWay = CalculateWind(1.0 / 60.0).largeGusts;

        EXPECT_NEAR(glm::length(way - firstWay), 0.0f, 1e-6f);
    }
}
