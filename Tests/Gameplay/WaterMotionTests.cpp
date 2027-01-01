#include "Gameplay/WaterMotion.h"

#include <gtest/gtest.h>

namespace SmallCaliber::Gameplay
{
    TEST(WaterMotionTests, SceneGetsEveryPushOnceWithItsTick)
    {
        WaterMotion motion;
        motion.StartTick();
        motion.Add({.speed = 1.0f});
        motion.StartTick();
        motion.StartTick();
        motion.Add({.speed = 2.0f});

        Renderer::Scene scene;
        motion.Take(scene);
        EXPECT_TRUE(scene.isWaterErased); // At the start of a level
        EXPECT_EQ(scene.newWaterTickCount, 3);
        ASSERT_EQ(scene.newWaterPushes.size(), 2);
        EXPECT_EQ(scene.newWaterPushes[0].tick, 0);
        EXPECT_EQ(scene.newWaterPushes[1].tick, 2);

        motion.Take(scene);
        EXPECT_FALSE(scene.isWaterErased);
        EXPECT_EQ(scene.newWaterTickCount, 0);
        EXPECT_TRUE(scene.newWaterPushes.empty());
    }

    TEST(WaterMotionTests, PushWithDelayComesLater)
    {
        WaterMotion motion;
        motion.StartTick();
        motion.Add({.speed = 1.0f}, 2);
        motion.StartTick();
        EXPECT_TRUE(motion.GetPushes().empty());

        motion.StartTick();
        ASSERT_EQ(motion.GetPushes().size(), 1);
        EXPECT_EQ(motion.GetPushes().front().tick, 2);

        motion.StartTick();
        EXPECT_EQ(motion.GetPushes().size(), 1);
    }

    TEST(WaterMotionTests, NothingIsLeftAfterClearing)
    {
        WaterMotion motion;
        motion.StartTick();
        motion.Add({.speed = 1.0f});
        motion.Clear();

        Renderer::Scene scene;
        motion.Take(scene);
        EXPECT_TRUE(scene.isWaterErased);
        EXPECT_EQ(scene.newWaterTickCount, 0);
        EXPECT_TRUE(scene.newWaterPushes.empty());
    }
}
