#include "Gameplay/PuffCloud.h"

#include <glm/vec3.hpp>
#include <gtest/gtest.h>

#include <vector>

namespace SmallCaliber::Gameplay
{
    namespace
    {
        constexpr glm::vec3 Up(0.0f, 1.0f, 0.0f);

        std::vector<Renderer::Puff> Collect(const PuffCloud& cloud, float interpolationFactor = 1.0f)
        {
            std::vector<Renderer::Puff> puffs;
            cloud.Collect(Up, interpolationFactor, puffs);

            return puffs;
        }
    }

    TEST(PuffCloudTests, PuffDisappearsWhenItsTimeIsOver)
    {
        PuffCloud cloud;
        cloud.Add(FlyingPuff{.lifeTime = 1.0f});

        cloud.Update(0.6f);
        EXPECT_EQ(cloud.GetCount(), 1);
        cloud.Update(0.6f);
        EXPECT_EQ(cloud.GetCount(), 0);
    }

    TEST(PuffCloudTests, PuffGrowsAndMeltsAway)
    {
        PuffCloud cloud;
        cloud.Add(FlyingPuff{.startRadius = 0.5f, .endRadius = 1.0f, .lifeTime = 1.0f, .opacity = 0.8f});
        EXPECT_FLOAT_EQ(Collect(cloud).front().opacity, 0.0f); // It does not pop up

        cloud.Update(0.3f);
        const Renderer::Puff young = Collect(cloud).front();
        cloud.Update(0.5f);
        const Renderer::Puff old = Collect(cloud).front();

        EXPECT_GT(young.radius, 0.5f);
        EXPECT_GT(old.radius, young.radius);
        EXPECT_LT(old.radius, 1.0f);
        EXPECT_LE(young.opacity, 0.8f);
        EXPECT_LT(old.opacity, young.opacity);
    }

    TEST(PuffCloudTests, AirStopsThePuffs)
    {
        PuffCloud cloud;
        cloud.Add(FlyingPuff{.velocity = {0.0f, 4.0f, 0.0f}, .lifeTime = 10.0f});

        cloud.Update(0.5f);
        const float first = Collect(cloud).front().position.y;
        cloud.Update(0.5f);
        const float second = Collect(cloud).front().position.y - first;

        EXPECT_GT(first, 0.0f);
        EXPECT_GT(second, 0.0f);
        EXPECT_LT(second, first * 0.5f);
    }

    TEST(PuffCloudTests, PictureIsBetweenTheLastTwoTicks)
    {
        PuffCloud cloud;
        cloud.Add(FlyingPuff{.velocity = {0.0f, 4.0f, 0.0f}, .lifeTime = 10.0f});
        cloud.Update(0.1f);
        cloud.Update(0.1f);

        const float before = Collect(cloud, 0.0f).front().position.y;
        const float after = Collect(cloud, 1.0f).front().position.y;
        EXPECT_NEAR(Collect(cloud, 0.5f).front().position.y, (before + after) * 0.5f, 0.0001f);
        EXPECT_LT(before, after);
    }

    TEST(PuffCloudTests, FarthestPuffsComeFirst)
    {
        PuffCloud cloud;
        for (const float height : {2.0f, 0.0f, 3.0f, 1.0f})
            cloud.Add(FlyingPuff{.position = {0.0f, height, 0.0f}});

        const std::vector<Renderer::Puff> puffs = Collect(cloud);
        ASSERT_EQ(puffs.size(), 4);
        for (std::size_t index = 0; index < puffs.size(); ++index)
            EXPECT_FLOAT_EQ(puffs[index].position.y, static_cast<float>(index));
    }

    TEST(PuffCloudTests, ClearRemovesEverything)
    {
        PuffCloud cloud;
        cloud.Add(FlyingPuff{});
        cloud.Clear();

        EXPECT_EQ(cloud.GetCount(), 0);
        EXPECT_TRUE(Collect(cloud).empty());
    }
}
