#include "Renderer/Jitter.h"

#include <glm/common.hpp>
#include <glm/vec4.hpp>
#include <gtest/gtest.h>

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
