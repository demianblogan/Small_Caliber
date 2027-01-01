#include "Gameplay/ShockWaves.h"

#include <gtest/gtest.h>

namespace SmallCaliber::Gameplay
{
    TEST(ShockWavesTests, RingRunsOutwardsAndDies)
    {
        ShockWaves waves;
        waves.Add(glm::vec2(1.0f, 2.0f), 1.0f);

        waves.Update(0.1f);
        const RunningBlast first = waves.GetBlasts().front();
        EXPECT_EQ(first.previousFront, 0.0f);
        EXPECT_GT(first.front, 1.0f);

        waves.Update(0.1f);
        const RunningBlast second = waves.GetBlasts().front();
        EXPECT_EQ(second.previousFront, first.front); // Nothing is left out between two ticks
        EXPECT_GT(second.front, first.front);
        EXPECT_LT(CalculateBlastPower(second, second.place + glm::vec2(5.0f, 0.0f)),
                  CalculateBlastPower(second, second.place + glm::vec2(1.0f, 0.0f)));

        waves.Update(2.0f);
        EXPECT_TRUE(waves.GetBlasts().empty());
    }

    TEST(ShockWavesTests, ConeBlowsOnlyForward)
    {
        ShockWaves waves;
        waves.AddCone(glm::vec2(0.0f), glm::vec2(1.0f, 0.0f), 1.0f);

        const RunningBlast& cone = waves.GetBlasts().front();
        EXPECT_GT(CalculateBlastPower(cone, glm::vec2(2.0f, 0.3f)), 0.3f);
        EXPECT_FLOAT_EQ(CalculateBlastPower(cone, glm::vec2(0.0f, 2.0f)), 0.0f);
        EXPECT_FLOAT_EQ(CalculateBlastPower(cone, glm::vec2(-2.0f, 0.0f)), 0.0f);
    }

    TEST(ShockWavesTests, NewestRingsComeFirstInThePicture)
    {
        ShockWaves waves;
        waves.Add(glm::vec2(1.0f, 0.0f), 1.0f);
        waves.Update(0.2f);
        waves.Add(glm::vec2(2.0f, 0.0f), 1.0f);

        Renderer::Scene scene;
        waves.Collect(0.5f, scene);
        ASSERT_EQ(scene.blasts.size(), 2);
        EXPECT_FLOAT_EQ(scene.blasts[0].place.x, 2.0f);
        EXPECT_FLOAT_EQ(scene.blasts[1].age, 0.1f); // Between the last two ticks

        waves.Clear();
        waves.Collect(1.0f, scene);
        EXPECT_TRUE(scene.blasts.empty());
    }
}
