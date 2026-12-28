#include "Gameplay/RollingBarrel.h"

#include <glm/geometric.hpp>
#include <glm/gtc/quaternion.hpp>
#include <glm/vec3.hpp>
#include <gtest/gtest.h>

#include <cmath>

namespace SmallCaliber::Gameplay
{
    void RollFor(RollingBarrel& barrel, float seconds)
    {
        for (float time = 0.0f; time < seconds; time += 1.0f / 60.0f)
            Roll(barrel, 0.0f, 1.0f / 60.0f);
    }

    constexpr RollingBarrel Kicked{.position = {0.0f, 0.5f, 0.0f}, .velocity = {0.0f, 1.0f, -5.0f}};

    TEST(RollingBarrelTests, FallsOnItsSideRollsAndRests)
    {
        RollingBarrel barrel = Kicked;
        RollFor(barrel, 8.0f);

        EXPECT_TRUE(barrel.isResting);
        EXPECT_NEAR(barrel.position.y, barrel.radius, 0.001f);
        EXPECT_LT(barrel.position.z, -2.0f);
        EXPECT_NEAR((CalculateRotation(barrel) * glm::vec3(0.0f, 1.0f, 0.0f)).y, 0.0f, 0.001f);
    }

    TEST(RollingBarrelTests, TopMovesForwardsWhileItRolls)
    {
        RollingBarrel barrel = Kicked;
        RollFor(barrel, 1.0f);

        // The point that is on top now.
        const glm::vec3 point = glm::inverse(CalculateRotation(barrel)) * glm::vec3(0.0f, barrel.radius, 0.0f);
        Roll(barrel, 0.0f, 1.0f / 60.0f);

        EXPECT_LT((CalculateRotation(barrel) * point).z, 0.0f);
    }

    TEST(RollingBarrelTests, CrushedOneIsFlatAndStops)
    {
        RollingBarrel barrel = Kicked;
        RollFor(barrel, 1.0f);
        const float place = barrel.position.z;
        barrel.isCrushed = true;
        RollFor(barrel, 2.0f);

        EXPECT_TRUE(barrel.isResting);
        EXPECT_LT(barrel.position.y, barrel.radius * 0.5f);
        EXPECT_NEAR(barrel.position.z, place, 0.6f);
    }
}
