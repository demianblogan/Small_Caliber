#include "Renderer/TextureTransitions.h"

#include <gtest/gtest.h>

#include <array>
#include <vector>

namespace SmallCaliber::Renderer
{
    TEST(TextureTransitions, TextureThatIsReadyDoesNotChange)
    {
        std::array usages{TextureUsage::ColorTarget, TextureUsage::DepthTarget};
        const std::array accesses{
            TextureAccess{.texture = 0, .usage = TextureUsage::ColorTarget},
            TextureAccess{.texture = 1, .usage = TextureUsage::DepthTarget},
        };

        EXPECT_TRUE(PlanTransitions(accesses, usages).empty());
    }

    TEST(TextureTransitions, OnlyUsedTexturesChange)
    {
        std::array usages{TextureUsage::ColorTarget, TextureUsage::ColorTarget, TextureUsage::Presenting};
        const std::array accesses{
            TextureAccess{.texture = 0, .usage = TextureUsage::ShaderInput},
            TextureAccess{.texture = 2, .usage = TextureUsage::ColorTarget},
        };

        const std::vector<TextureTransition> transitions = PlanTransitions(accesses, usages);

        const std::vector<TextureTransition> expected{
            {.texture = 0, .before = TextureUsage::ColorTarget, .after = TextureUsage::ShaderInput},
            {.texture = 2, .before = TextureUsage::Presenting, .after = TextureUsage::ColorTarget},
        };
        EXPECT_EQ(transitions, expected);
        EXPECT_EQ(usages, (std::array{TextureUsage::ShaderInput, TextureUsage::ColorTarget, TextureUsage::ColorTarget}));
    }

    TEST(TextureTransitions, SecondReaderNeedsNoTransition)
    {
        std::array usages{TextureUsage::ColorTarget};
        const std::array accesses{TextureAccess{.texture = 0, .usage = TextureUsage::ShaderInput}};

        EXPECT_EQ(PlanTransitions(accesses, usages).size(), 1u);
        EXPECT_TRUE(PlanTransitions(accesses, usages).empty());
    }

    TEST(TextureTransitions, TextureThatIsReadTwiceInOneStepChangesOnce)
    {
        std::array usages{TextureUsage::ColorTarget};
        const std::array accesses{
            TextureAccess{.texture = 0, .usage = TextureUsage::ShaderInput},
            TextureAccess{.texture = 0, .usage = TextureUsage::ShaderInput},
        };

        EXPECT_EQ(PlanTransitions(accesses, usages).size(), 1u);
    }

    TEST(TextureTransitions, NextFrameStartsWhereTheLastOneEnded)
    {
        std::array usages{TextureUsage::ColorTarget};
        const std::array drawing{TextureAccess{.texture = 0, .usage = TextureUsage::ColorTarget}};
        const std::array reading{TextureAccess{.texture = 0, .usage = TextureUsage::ShaderInput}};
        EXPECT_TRUE(PlanTransitions(drawing, usages).empty());
        EXPECT_EQ(PlanTransitions(reading, usages).size(), 1u);

        const std::vector<TextureTransition> transitions = PlanTransitions(drawing, usages);

        const std::vector<TextureTransition> expected{
            {.texture = 0, .before = TextureUsage::ShaderInput, .after = TextureUsage::ColorTarget},
        };
        EXPECT_EQ(transitions, expected);
    }

    TEST(TextureTransitions, EveryUsageHasItsOwnState)
    {
        EXPECT_EQ(GetResourceState(TextureUsage::ColorTarget), D3D12_RESOURCE_STATE_RENDER_TARGET);
        EXPECT_EQ(GetResourceState(TextureUsage::DepthTarget), D3D12_RESOURCE_STATE_DEPTH_WRITE);
        EXPECT_EQ(GetResourceState(TextureUsage::ShaderInput), D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
        EXPECT_EQ(GetResourceState(TextureUsage::Presenting), D3D12_RESOURCE_STATE_PRESENT);
    }
}
