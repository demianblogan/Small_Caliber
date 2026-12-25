#pragma once

#include <chrono>

namespace SmallCaliber::Core
{
    // Never jumps, even if the user changes the time of the system.
    using Clock = std::chrono::steady_clock;

    // A moment: "when".
    using TimePoint = Clock::time_point;

    // A length of time: "how long". Whole nanoseconds, so adding up many frames loses nothing to rounding.
    using Duration = Clock::duration;

    // For calculations such as speed * time.
    [[nodiscard]] constexpr float ConvertToSeconds(Duration duration) noexcept
    {
        return std::chrono::duration<float>(duration).count();
    }
}
