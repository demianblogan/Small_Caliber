#pragma once

#include "Gameplay/Missions.h"

#include <optional>
#include <span>

namespace SmallCaliber::Gameplay
{
    // What has happened since the start of the level. The shots and the hits are those of the players.
    struct BattleCounts
    {
        int shots = 0;
        int hits = 0;
        int hitsTaken = 0;
        int enemies = 0;
        int destroyedEnemies = 0;

        // How many shots have hit an enemy, in percent.
        [[nodiscard]] int CalculateAccuracy() const noexcept;
    };

    // How a level has ended. Nothing in it changes any more.
    struct LevelResult
    {
        bool isWon = false;
        double time = 0.0;              // Since the start of the level, in seconds
        std::optional<int> starSeconds; // See Level::starSeconds
        BattleCounts counts;

        // Whole seconds, so that the player never sees the right time without the star.
        [[nodiscard]] int GetSeconds() const noexcept;
    };

    // A level that was lost has none.
    struct LevelStars
    {
        bool isFast = false;
        bool isUntouched = false; // Not hit once
        bool isAdditionalDone = false;

        [[nodiscard]] bool operator==(const LevelStars&) const = default;
    };

    // Whether the level is won or lost. Empty while the player has something to do; a level without main missions cannot be
    // won.
    [[nodiscard]] std::optional<bool> FindOutcome(std::span<const MissionState> missions, bool isPlayerLeft);

    [[nodiscard]] LevelStars FindStars(const LevelResult& result, std::span<const MissionState> missions);
}
