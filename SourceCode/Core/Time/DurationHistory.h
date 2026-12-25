#pragma once

#include "Core/Time/Clock.h"

#include <array>
#include <cstddef>

namespace SmallCaliber::Core
{
    // Remembers the last measurements of something that is measured in every frame. Older ones are forgotten.
    class DurationHistory
    {
    public:
        // 4 seconds at 60 FPS.
        static constexpr std::size_t Capacity = 240;

        void Add(Duration duration) noexcept;

        [[nodiscard]] std::size_t GetCount() const noexcept;

        // The oldest measurement has the index 0. The index must be less than GetCount().
        [[nodiscard]] Duration Get(std::size_t index) const;

        // Both are 0 while there are no measurements.
        [[nodiscard]] Duration GetAverage() const;
        [[nodiscard]] Duration GetLongest() const;

    private:
        std::array<Duration, Capacity> m_durations{};
        std::size_t m_count = 0;
        std::size_t m_nextIndex = 0; // When the array is full, the oldest measurement is here
    };
}
