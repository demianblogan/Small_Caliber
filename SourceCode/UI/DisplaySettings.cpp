#include "UI/DisplaySettings.h"

namespace SmallCaliber::UI
{
    int GetUsedFPSLimit(const DisplaySettings& settings) noexcept
    {
        return settings.isVSyncOn ? 0 : settings.FPSLimit;
    }
}
