#pragma once

#include "Gameplay/LevelResult.h"
#include "Gameplay/Missions.h"

#include <cstdint>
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

    enum class ReportButton : std::uint8_t
    {
        MainMenu,
        Restart,
        Continue,
        FirstLevel, // On the sheet after the last level
    };

    // What the player does with the report, and how far it is, for its sounds.
    struct LevelReportState
    {
        std::optional<ReportButton> clickedButton;
        std::optional<ReportButton> hoveredButton; // Only one that can be clicked
        float stampAge = -1.0f;                    // In seconds since the stamp was pressed on it, below 0 before that
        int starCount = 0;                         // The won stars that are there already
    };

    // Draws the report at the end of a level over the darkened game: a sheet of paper with a stamp and buttons below it.
    // What was drawn over the game before fades away. Without canContinue the button for it is pale. Called like
    // DrawArmorBar(). Without a font, the one of the tools is used.
    [[nodiscard]] LevelReportState DrawLevelReport(const Gameplay::LevelResult& result,
                                                   std::span<const Gameplay::MissionState> missions,
                                                   std::string_view levelTitle, bool canContinue, float age,
                                                   ImFont* handwriting, ImFont* numberFont);

    // Takes the place of the report when there is no next level yet. It only has a button to the first one.
    [[nodiscard]] LevelReportState DrawCampaignEnd(float age, ImFont* handwriting, ImFont* numberFont);
}
