#include "Core/Profiling/VideoCardTimeline.h"

#ifdef SMALL_CALIBER_PROFILER

    #include "Core/Time/Clock.h"

    #include <tracy/TracyC.h>

    #include <chrono>
    #include <cstddef>

namespace SmallCaliber::Core
{
    namespace
    {
        // There is one card and one queue of commands.
        constexpr std::uint8_t Context = 0;

        TimePoint lastSynchronization;

        // The profiler wants a number for every moment, and a pass has two.
        std::uint16_t GetStartQuery(std::uint16_t number)
        {
            return static_cast<std::uint16_t>(number * 2);
        }

        std::uint16_t GetEndQuery(std::uint16_t number)
        {
            return static_cast<std::uint16_t>(number * 2 + 1);
        }

        void SendTime(std::uint16_t query, std::uint64_t time)
        {
            ___tracy_emit_gpu_time_serial(
                ___tracy_gpu_time_data{.gpuTime = static_cast<std::int64_t>(time), .queryId = query, .context = Context});
        }
    }

    void VideoCardTimeline::Start(std::uint64_t currentTime, std::uint64_t ticksPerSecond)
    {
        // As in TracyQueue.hpp, which is not meant for others.
        constexpr std::uint8_t IsSynchronized = 1;
        constexpr std::uint8_t Direct3D12 = 4;

        lastSynchronization = Clock::now();
        ___tracy_emit_gpu_new_context_serial(___tracy_gpu_new_context_data{
            .gpuTime = static_cast<std::int64_t>(currentTime),
            .period = 1.0e9f / static_cast<float>(ticksPerSecond), // Nanoseconds in a tick
            .context = Context,
            .flags = IsSynchronized,
            .type = Direct3D12,
        });
    }

    void VideoCardTimeline::Synchronize(std::uint64_t currentTime)
    {
        const TimePoint now = Clock::now();
        const auto passed = std::chrono::duration_cast<std::chrono::nanoseconds>(now - lastSynchronization);
        lastSynchronization = now;
        ___tracy_emit_gpu_calibration_serial(___tracy_gpu_calibration_data{
            .gpuTime = static_cast<std::int64_t>(currentTime), .cpuDelta = passed.count(), .context = Context});
    }

    void VideoCardTimeline::StartPass(std::uint16_t number, std::string_view name)
    {
        constexpr std::string_view File = __FILE__;
        constexpr std::string_view Function = "Video card";

        // The profiler gives the memory of this description back itself.
        const std::uint64_t description = ___tracy_alloc_srcloc_name(__LINE__, File.data(), File.size(), Function.data(),
                                                                     Function.size(), name.data(), name.size(), 0);
        ___tracy_emit_gpu_zone_begin_alloc_serial(
            ___tracy_gpu_zone_begin_data{.srcloc = description, .queryId = GetStartQuery(number), .context = Context});
    }

    void VideoCardTimeline::FinishPass(std::uint16_t number)
    {
        ___tracy_emit_gpu_zone_end_serial(___tracy_gpu_zone_end_data{.queryId = GetEndQuery(number), .context = Context});
    }

    void VideoCardTimeline::SetPassTimes(std::uint16_t number, std::uint64_t startTime, std::uint64_t endTime)
    {
        SendTime(GetStartQuery(number), startTime);
        SendTime(GetEndQuery(number), endTime);
    }
}

#else

namespace SmallCaliber::Core
{
    void VideoCardTimeline::Start(std::uint64_t, std::uint64_t)
    {}

    void VideoCardTimeline::Synchronize(std::uint64_t)
    {}

    void VideoCardTimeline::StartPass(std::uint16_t, std::string_view)
    {}

    void VideoCardTimeline::FinishPass(std::uint16_t)
    {}

    void VideoCardTimeline::SetPassTimes(std::uint16_t, std::uint64_t, std::uint64_t)
    {}
}

#endif
