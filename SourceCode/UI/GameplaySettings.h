#pragma once

namespace SmallCaliber::UI
{
    // What the player chooses about how the game is played.
    struct GameplaySettings
    {
        static constexpr int MinAimSize = 50;
        static constexpr int MaxAimSize = 200;

        int aimSize = 100; // In percent

        // Whether the health that a shell of the player has taken flies up beside the enemy.
        bool areDamageNumbersShown = true;

        // Whether a small bar shows the armor of every enemy that was hit.
        bool areEnemyBarsShown = true;

        // Whether the aim of a gamepad slows down at enemies. The mouse needs no help.
        bool isAimAssistOn = true;

        // Otherwise the tape at the edge of the level is seen only near a player.
        bool isTapeAlwaysVisible = false;

        // Whether shots and blows push the camera for a moment. Some people get sick from it.
        bool isCameraShakeOn = true;

        // Whether the camera moves towards the aim at the edge of the picture. Otherwise the tank stays in the middle.
        bool isCameraFollowingAim = true;

        bool operator==(const GameplaySettings&) const = default;
    };
}
