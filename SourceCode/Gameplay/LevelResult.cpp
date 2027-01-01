#include "Gameplay/LevelResult.h"

#include <algorithm>

namespace SmallCaliber::Gameplay
{
    int BattleCounts::CalculateAccuracy() const noexcept
    {
        return shots > 0 ? std::min(hits * 100 / shots, 100) : 0;
    }

    int LevelResult::GetSeconds() const noexcept
    {
        return static_cast<int>(time);
    }

    std::optional<bool> FindOutcome(std::span<const MissionState> missions, bool isPlayerLeft)
    {
        if (!isPlayerLeft)
            return false;

        bool isAnythingDone = false;
        bool isAnythingOpen = false;
        for (const MissionState& mission : missions)
        {
            if (mission.isAdditional)
                continue;
            if (mission.result == MissionResult::Failed)
                return false;

            (mission.result == MissionResult::Done ? isAnythingDone : isAnythingOpen) = true;
        }

        return isAnythingDone && !isAnythingOpen ? std::optional(true) : std::nullopt;
    }

    LevelStars FindStars(const LevelResult& result, std::span<const MissionState> missions)
    {
        if (!result.isWon)
            return {};

        const auto isAdditional = [](const MissionState& mission) { return mission.isAdditional; };
        const auto isDone = [&](const MissionState& mission)
        { return !isAdditional(mission) || mission.result == MissionResult::Done; };

        return LevelStars{
            .isFast = result.starSeconds.has_value() && result.GetSeconds() <= *result.starSeconds,
            .isUntouched = result.counts.hitsTaken == 0,
            .isAdditionalDone = std::ranges::any_of(missions, isAdditional) && std::ranges::all_of(missions, isDone),
        };
    }
}
