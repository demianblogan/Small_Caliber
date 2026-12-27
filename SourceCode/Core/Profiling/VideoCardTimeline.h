#pragma once

#include <cstdint>
#include <string_view>

namespace SmallCaliber::Core
{
    // The work of the video card in the profiler Tracy, on one timeline with the processor. Without the profiler, the
    // functions do nothing.
    //
    // A pass is first announced, while the processor writes its commands. Its times follow later, when the card has run them.
    // The number of a pass may be used again after that. The times are ticks of the clock of the card.
    namespace VideoCardTimeline
    {
        // Called once, before everything else, with the time of this moment.
        void Start(std::uint64_t currentTime, std::uint64_t ticksPerSecond);

        // The two clocks run apart slowly, so the profiler has to be told now and then which time it is on the card.
        void Synchronize(std::uint64_t currentTime);

        void StartPass(std::uint16_t number, std::string_view name);
        void FinishPass(std::uint16_t number);
        void SetPassTimes(std::uint16_t number, std::uint64_t startTime, std::uint64_t endTime);
    }
}
