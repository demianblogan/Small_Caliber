#pragma once

#include "Gameplay/Level.h"

#include <entt/entity/registry.hpp>

#include <optional>
#include <span>
#include <string>
#include <vector>

namespace SmallCaliber::Gameplay
{
    enum class MissionResult
    {
        Open,
        Done,
        Failed,
    };

    // How far the player has come with a mission.
    struct MissionState
    {
        std::string title;
        bool isAdditional = false;
        bool isHidden = false; // The player does not know of it yet
        MissionResult result = MissionResult::Open;

        // For ReachPlace: whether it counts by now if a player comes there.
        bool isReachable = false;

        // How much of it is done. Without a total there is nothing to count.
        int count = 0;
        int total = 0;

        std::optional<float> secondsLeft;
    };

    // It has a type and targets, and its text is there.
    [[nodiscard]] bool IsFinished(const Mission& mission, const LevelTexts& texts);

    // What the game plays: it leaves out the missions that the designer has not finished.
    [[nodiscard]] std::vector<Mission> CollectFinishedMissions(const Level& level);

    // For the start of a level, in the order of the missions. All of them have to be finished, here and below.
    [[nodiscard]] std::vector<MissionState> StartMissions(std::span<const Mission> missions,
                                                          std::span<const EnemyPlace> enemies, const LevelTexts& texts);

    // Looks at the tanks once per tick. What is done stays done.
    void UpdateMissions(std::span<const Mission> missions, const entt::registry& registry, std::span<MissionState> states);
}
