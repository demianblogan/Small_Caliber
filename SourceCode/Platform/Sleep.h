#pragma once

#include "Core/Time/Clock.h"

namespace SmallCaliber::Platform
{
    // Waits almost exactly this long. An ordinary sleep of Windows can last a few milliseconds too long, which is much for
    // a frame. The end of the wait keeps the processor busy, so this is only for short waits.
    void SleepPrecisely(Core::Duration duration);
}
