#pragma once

// Marks for the profiler Tracy. They are active only in a build with the CMake option SMALL_CALIBER_PROFILER and disappear
// from every other one.
//
//   PROFILE_ZONE("Name");   The time until the end of the block, inside of the zones around it
//   PROFILE_FRAME();        The end of a frame

#ifdef SMALL_CALIBER_PROFILER
    #include <tracy/Tracy.hpp>

    #define PROFILE_ZONE(name) ZoneScopedN(name)
    #define PROFILE_FRAME() FrameMark
#else
    #define PROFILE_ZONE(name) static_cast<void>(0)
    #define PROFILE_FRAME() static_cast<void>(0)
#endif
