#include "Renderer/Jitter.h"

#include <glm/common.hpp>
#include <glm/vec4.hpp>
#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>

namespace SmallCaliber::Renderer
{
    TEST(JitterTests, PlacesStayInsideOfThePixelAndAreSpreadEvenly)
    {
        glm::vec2 sum(0.0f);
        for (std::uint32_t frame = 0; frame < JitterLength; ++frame)
        {
            const glm::vec2 jitter = CalculateJitter(frame);
            EXPECT_LE(glm::abs(jitter.x), 0.5f);
            EXPECT_LE(glm::abs(jitter.y), 0.5f);
            sum += jitter;
        }

        // Otherwise the whole picture would stand a little beside its place.
        EXPECT_NEAR(sum.x / static_cast<float>(JitterLength), 0.0f, 0.07f);
        EXPECT_NEAR(sum.y / static_cast<float>(JitterLength), 0.0f, 0.07f);
    }

    TEST(JitterTests, PlacesDifferAndThenRepeat)
    {
        for (std::uint32_t frame = 1; frame < JitterLength; ++frame)
            EXPECT_NE(CalculateJitter(frame), CalculateJitter(0));

        EXPECT_EQ(CalculateJitter(JitterLength), CalculateJitter(0));
    }

    TEST(JitterTests, SmallerSceneHasMorePlaces)
    {
        constexpr Platform::WindowSize Picture{.width = 1920, .height = 1080};
        EXPECT_EQ(CalculateJitterLength(Picture, Picture), JitterLength);
        EXPECT_EQ(CalculateJitterLength({.width = 1280, .height = 720}, Picture), 18u);
        EXPECT_EQ(CalculateJitterLength({.width = 960, .height = 540}, Picture), 32u);

        EXPECT_NE(CalculateJitter(JitterLength, 18), CalculateJitter(0, 18));
        EXPECT_EQ(CalculateJitter(18, 18), CalculateJitter(0, 18));
    }

    TEST(JitterTests, SamplesOfNeighboringFramesLeaveNoLargeGap)
    {
        constexpr std::uint32_t FrameCount = 10;
        std::array<float, FrameCount> turns{};
        for (std::uint32_t frame = 0; frame < FrameCount; ++frame)
            turns[frame] = CalculateSampleTurn(500 + frame);

        std::ranges::sort(turns);
        EXPECT_GE(turns.front(), 0.0f);
        EXPECT_LT(turns.back(), 1.0f);

        // Evenly spread they would have gaps of 0.1.
        float largestGap = turns.front() + 1.0f - turns.back();
        for (std::size_t index = 1; index < turns.size(); ++index)
            largestGap = std::max(largestGap, turns[index] - turns[index - 1]);
        EXPECT_LT(largestGap, 0.2f);
    }

    TEST(JitterTests, PictureMovesByPixelsAtAnyDistance)
    {
        constexpr Platform::WindowSize Size{.width = 200, .height = 100};

        // A quarter of a pixel to the right and half a pixel down.
        const glm::mat4 moved = MovePicture(glm::mat4(1.0f), ConvertJitter(glm::vec2(0.25f, 0.5f), Size));
        for (const float w : {1.0f, 40.0f})
        {
            const glm::vec4 point = moved * glm::vec4(0.0f, 0.0f, 0.0f, w);
            EXPECT_NEAR(point.x / point.w, 0.25f * 2.0f / 200.0f, 1e-6f);
            EXPECT_NEAR(point.y / point.w, -0.5f * 2.0f / 100.0f, 1e-6f);
        }
    }
}
