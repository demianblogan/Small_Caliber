#include "Gameplay/RollingBale.h"

#include <glm/geometric.hpp>
#include <gtest/gtest.h>

#include <cmath>

namespace SmallCaliber::Gameplay
{
    namespace
    {
        constexpr float TickTime = 1.0f / 60.0f;

        void Wait(RollingBale& bale, float seconds)
        {
            for (float time = 0.0f; time < seconds; time += TickTime)
                Roll(bale, 0.0f, TickTime);
        }
    }

    TEST(RollingBaleTests, RollsAcrossItsAxisWithoutSliding)
    {
        RollingBale bale{.position = {0.0f, 0.75f, 0.0f}};
        Push(bale, glm::vec2(0.0f, -1.0f), 2.0f);
        Wait(bale, 0.5f);

        // The top goes ahead, as far as the bale has got.
        const float way = -bale.position.z;
        const glm::vec3 mark = bale.rotation * glm::vec3(0.0f, 1.0f, 0.0f);
        EXPECT_GT(way, 0.5f);
        EXPECT_NEAR(std::atan2(-mark.z, mark.y), way / bale.radius, 0.05f);

        Wait(bale, 10.0f);
        EXPECT_TRUE(bale.isResting);
        EXPECT_NEAR(bale.position.y, bale.radius, 1e-4f);
        EXPECT_LT(-bale.position.z, 4.0f);
    }

    TEST(RollingBaleTests, TurnsWhenItIsPushedAtItsEnd)
    {
        RollingBale bale{.position = {0.0f, 0.75f, 0.0f}};
        for (int tick = 0; tick < 90; ++tick)
        {
            Push(bale, glm::vec2(1.0f, 0.0f), 3.0f);
            Roll(bale, 0.0f, TickTime);
        }

        EXPECT_LT(std::abs(bale.axis.x), 0.15f);
        EXPECT_NEAR(glm::distance(bale.rotation * glm::vec3(1.0f, 0.0f, 0.0f), bale.axis), 0.0f, 0.01f);
        EXPECT_GT(bale.position.x, 3.0f);
    }

    TEST(RollingBaleTests, TornOneFallsFlatOnTheGround)
    {
        RollingBale bale{.position = {0.0f, 0.75f, 0.0f}, .velocity = {0.0f, 3.0f}, .isTorn = true};
        Wait(bale, 2.0f);

        EXPECT_TRUE(bale.isResting);
        EXPECT_LT(bale.position.y, 0.1f);
        EXPECT_LT(bale.position.z, 0.5f);
    }
}
