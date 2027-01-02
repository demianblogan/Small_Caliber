#pragma once

#include "Gameplay/LevelResult.h"
#include "Gameplay/Missions.h"

#include <cstddef>
#include <optional>
#include <span>
#include <string_view>

struct ImFont;

namespace SmallCaliber::UI
{
    // For how many seconds the report has been shown. Empty while the level is played and for a moment after its end, so that
    // the player sees the last explosion. The time is the one of the level.
    [[nodiscard]] std::optional<float> FindLevelReportAge(const std::optional<Gameplay::LevelResult>& result,
                                                          double levelTime);

    // How far the report is, for its sounds.
    struct LevelReportState
    {
        bool isRestartClicked = false;
        std::optional<std::size_t> hoveredButton; // Only one that can be clicked
        float stampAge = -1.0f;                   // In seconds since the stamp was pressed on it, below 0 before that
        int starCount = 0;                        // The won stars that are there already
    };

    // Draws the report at the end of a level over the darkened game: a sheet of paper with a stamp and buttons below it.
    // What was drawn
    // over the game before fades away. Called like DrawArmorBar(). Without a font, the one of the tools is used.
    [[nodiscard]] LevelReportState DrawLevelReport(const Gameplay::LevelResult& result,
                                                   std::span<const Gameplay::MissionState> missions,
                                                   std::string_view levelTitle, float age, ImFont* handwriting,
                                                   ImFont* numberFont);
}
