#include "Platform/Sleep.h"

#include <SDL3/SDL.h>

#include <chrono>

namespace SmallCaliber::Platform
{
    void SleepPrecisely(Core::Duration duration)
    {
        if (duration <= Core::Duration::zero())
            return;

        SDL_DelayPrecise(static_cast<Uint64>(std::chrono::duration_cast<std::chrono::nanoseconds>(duration).count()));
    }
}
