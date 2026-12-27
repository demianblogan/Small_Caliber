#pragma once

namespace SmallCaliber::Core
{
    // True in Debug builds, false in Release. Used in ordinary code instead of #ifdef.
#ifdef NDEBUG
    inline constexpr bool IsDebugBuild = false;
#else
    inline constexpr bool IsDebugBuild = true;
#endif

    // True if the game sends its times to the profiler Tracy, see Profiler.h.
#ifdef SMALL_CALIBER_PROFILER
    inline constexpr bool IsProfilerBuild = true;
#else
    inline constexpr bool IsProfilerBuild = false;
#endif
}
