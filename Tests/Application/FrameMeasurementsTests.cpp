#include "Application/FrameMeasurements.h"

#include <gtest/gtest.h>

#include <array>
#include <chrono>

namespace SmallCaliber
{
    using namespace std::chrono_literals;

    TEST(FrameMeasurementsTests, WithoutFramesEverythingIsZero)
    {
        const MeasurementSummary summary = FrameMeasurements{}.Summarize();

        EXPECT_EQ(summary.FPS, 0.0f);
        EXPECT_EQ(summary.slowestFPS, 0.0f);
        EXPECT_TRUE(summary.passes.empty());
    }

    TEST(FrameMeasurementsTests, SlowFramesAreSeenBesideTheAverage)
    {
        // 198 frames of 10 ms and two of 60 ms, which are the slowest hundredth.
        FrameMeasurements measurements;
        for (int frame = 0; frame < 200; ++frame)
            measurements.Add(FrameMeasurement{.frame = frame % 100 == 50 ? 60ms : 10ms, .processor = 1ms, .videoCard = 8ms},
                             {});

        const MeasurementSummary summary = measurements.Summarize();
        EXPECT_NEAR(summary.FPS, 200.0f / 2.1f, 0.01f);
        EXPECT_NEAR(summary.slowestFPS, 1000.0f / 60.0f, 0.01f);
        EXPECT_EQ(summary.longestFrame, 60ms);
        EXPECT_EQ(summary.processor, 1ms);
        EXPECT_EQ(summary.videoCard, 8ms);
    }

    TEST(FrameMeasurementsTests, PassesAreAveragedByTheirNames)
    {
        const std::array first{Renderer::PassTime{.name = "Shadows", .time = 1ms},
                               Renderer::PassTime{.name = "Scene", .time = 4ms}};
        const std::array second{Renderer::PassTime{.name = "Shadows", .time = 3ms},
                                Renderer::PassTime{.name = "Scene", .time = 6ms}};

        FrameMeasurements measurements;
        measurements.Add(FrameMeasurement{.frame = 10ms}, first);
        measurements.Add(FrameMeasurement{.frame = 10ms}, second);

        const std::vector<Renderer::PassTime> expected{{.name = "Shadows", .time = 2ms}, {.name = "Scene", .time = 5ms}};
        EXPECT_EQ(measurements.Summarize().passes, expected);
    }
}
