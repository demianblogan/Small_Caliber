#pragma once

namespace SmallCaliber::Core
{
    // True in Debug builds, false in Release. Used in ordinary code instead of #ifdef.
#ifdef NDEBUG
    inline constexpr bool IsDebugBuild = false;
#else
    inline constexpr bool IsDebugBuild = true;
#endif
}
