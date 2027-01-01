#pragma once

#include "Gameplay/AimSettings.h"

namespace SmallCaliber::UI
{
    // What the player chooses about how the game is played.
    struct GameplaySettings
    {
        Gameplay::AimSettings aim;

        // Whether the aim of a gamepad slows down at enemies. The mouse needs no help.
        bool isAimAssistOn = true;

        // Otherwise the tape at the edge of the level is seen only near a player.
        bool isTapeAlwaysVisible = false;

        // Whether shots and blows push the camera for a moment. Some people get sick from it.
        bool isCameraShakeOn = true;

        bool operator==(const GameplaySettings&) const = default;
    };
}
