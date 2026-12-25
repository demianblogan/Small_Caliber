#pragma once

#include "Core/Time/Clock.h"

namespace SmallCaliber::Core
{
    // Turns frames of any length into ticks: steps of the simulation that all have the same length. Movement and physics
    // therefore give the same result at any frame rate.
    //
    // Time that is not enough for a whole tick waits for the next frame. With ticks of 16.7 ms:
    //   a frame of 40 ms: 2 ticks, 6.7 ms wait
    //   a frame of  7 ms: 0 ticks, 13.7 ms wait
    //   a frame of  7 ms: 1 tick,  4.0 ms wait
    class FixedTimestep
    {
    public:
        // ticksPerSecond must be greater than 0.
        explicit FixedTimestep(int ticksPerSecond) noexcept;

        // Adds the time of a frame, which must not be negative. Returns how many ticks have to be simulated now.
        [[nodiscard]] int Advance(Duration frameTime) noexcept;

        [[nodiscard]] Duration GetTickDuration() const noexcept;

        // The part of the next tick that has already passed, from 0 to 1. Objects are drawn this far between their last
        // two simulated positions: without it, movement would jerk whenever the frame rate is not equal to the tick
        // rate.
        [[nodiscard]] float GetInterpolationFactor() const noexcept;

    private:
        Duration m_tickDuration = Duration::zero();
        Duration m_waitingTime = Duration::zero();
    };
}
