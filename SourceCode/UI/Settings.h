#pragma once

#include "UI/DisplaySettings.h"
#include "UI/LogWindow.h"

namespace SmallCaliber::UI
{
    // Everything that is kept between two runs of the game.
    struct Settings
    {
        DisplaySettings display;
        LogWindowSettings logWindow;

        bool operator==(const Settings&) const = default;
    };
}
