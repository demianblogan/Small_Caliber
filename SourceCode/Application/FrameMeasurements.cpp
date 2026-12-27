#include "Application/FrameMeasurements.h"

#include <algorithm>
#include <chrono>
#include <cstddef>
#include <functional>

namespace SmallCaliber
{
    using namespace Core;

    namespace
    {
        float CalculateFPS(Duration time, std::size_t frameCount)
        {
            return time > Duration::zero() ? static_cast<float>(frameCount) / ConvertToSeconds(time) : 0.0f;
        }
    }

    void FrameMeasurements::Add(const FrameMeasurement& measurement, std::span<const Renderer::PassTime> passes)
    {
        m_measurements.push_back(measurement);

        for (const Renderer::PassTime& pass : passes)
        {
            const auto sum = std::ranges::find(m_passSums, pass.name, &Renderer::PassTime::name);
            if (sum == m_passSums.end())
                m_passSums.push_back(pass);
            else
                sum->time += pass.time;
        }
    }

    MeasurementSummary FrameMeasurements::Summarize() const
    {
        if (m_measurements.empty())
            return {};

        FrameMeasurement sum;
        std::vector<Duration> frameTimes;
        for (const FrameMeasurement& measurement : m_measurements)
        {
            sum.frame += measurement.frame;
            sum.processor += measurement.processor;
            sum.videoCard += measurement.videoCard;
            frameTimes.push_back(measurement.frame);
        }

        std::ranges::sort(frameTimes, std::greater{});
        const std::size_t slowCount = std::max<std::size_t>(frameTimes.size() / 100, 1);
        Duration slowSum{};
        for (std::size_t index = 0; index < slowCount; ++index)
            slowSum += frameTimes[index];

        const auto count = static_cast<Duration::rep>(m_measurements.size());
        MeasurementSummary summary{
            .FPS = CalculateFPS(sum.frame, m_measurements.size()),
            .slowestFPS = CalculateFPS(slowSum, slowCount),
            .longestFrame = frameTimes.front(),
            .processor = sum.processor / count,
            .videoCard = sum.videoCard / count,
            .passes = m_passSums,
        };
        for (Renderer::PassTime& pass : summary.passes)
            pass.time /= count;

        return summary;
    }
}
