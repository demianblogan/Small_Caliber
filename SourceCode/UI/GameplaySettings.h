#pragma once

#include "Gameplay/AimSettings.h"

namespace SmallCaliber::UI
{
    // What the player chooses about how the game is played.
    struct GameplaySettings
    {
        Gameplay::AimSettings aim;

        // Otherwise the tape at the edge of the level is seen only near a player.
        bool isTapeAlwaysVisible = false;

        // The pointer of the mouse cannot leave the window while the game is played.
        bool isPointerKept = true;

        bool operator==(const GameplaySettings&) const = default;
    };
}
