#include "Gameplay/FlyingGlows.h"

#include <glm/geometric.hpp>
#include <gtest/gtest.h>

namespace SmallCaliber::Gameplay
{
    namespace
    {
        Renderer::Scene Collect(const FlyingGlows& glows, float interpolationFactor = 1.0f)
        {
            Renderer::Scene scene;
            glows.Collect(interpolationFactor, scene);

            return scene;
        }
    }

    TEST(FlyingGlowsTests, GlowFadesAndDisappears)
    {
        FlyingGlows glows;
        glows.Add(FlyingGlow{.startSize = 1.0f, .endSize = 2.0f, .lifeTime = 1.0f});
        EXPECT_FLOAT_EQ(Collect(glows).glows.at(0).opacity, 1.0f); // A flash is there at once

        glows.Update(0.5f);
        const Renderer::Glow glow = Collect(glows).glows.at(0);
        EXPECT_FLOAT_EQ(glow.halfLength, 1.5f);
        EXPECT_FLOAT_EQ(glow.age, 0.5f);
        EXPECT_LT(glow.opacity, 1.0f);

        glows.Update(0.6f);
        EXPECT_EQ(glows.GetCount(), 0);
    }

    TEST(FlyingGlowsTests, SparkFallsAndPointsWhereItFlies)
    {
        FlyingGlows glows;
        glows.Add(FlyingGlow{.velocity = glm::vec3(2.0f, 0.0f, 0.0f), .lifeTime = 1.0f, .fall = 10.0f});
        glows.Update(0.2f);

        const Renderer::Glow glow = Collect(glows).glows.at(0);
        EXPECT_GT(glow.position.x, 0.0f);
        EXPECT_LT(glow.position.y, 0.0f);
        EXPECT_LT(glow.direction.y, -0.1f);
        EXPECT_NEAR(glm::length(glow.direction), 1.0f, 1e-4f);
        EXPECT_NEAR(Collect(glows, 0.5f).glows.at(0).position.x, 0.2f, 1e-4f);
    }

    TEST(FlyingGlowsTests, LampGoesOutAndTheNewestComesFirst)
    {
        FlyingGlows glows;
        glows.AddLamp(FadingLamp{.lamp = {.position = glm::vec3(1.0f)}, .lifeTime = 1.0f});
        glows.Update(0.5f);
        glows.AddLamp(FadingLamp{.lamp = {.position = glm::vec3(2.0f)}, .lifeTime = 1.0f});

        const Renderer::Scene scene = Collect(glows);
        ASSERT_EQ(scene.lamps.size(), 2);
        EXPECT_EQ(scene.lamps[0].position, glm::vec3(2.0f));
        EXPECT_FLOAT_EQ(scene.lamps[1].color.r, 0.5f);

        glows.Update(0.6f);
        EXPECT_EQ(Collect(glows).lamps.size(), 1);
        glows.Clear();
        EXPECT_TRUE(Collect(glows).lamps.empty());
    }
}
