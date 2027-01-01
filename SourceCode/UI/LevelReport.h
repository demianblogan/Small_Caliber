#pragma once

#include "Gameplay/LevelResult.h"
#include "Gameplay/Missions.h"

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

    // Draws the report at the end of a level over the darkened game: a sheet of paper with a stamp and buttons below it.
    // What was drawn
    // over the game before fades away. Called like DrawArmorBar(). Without a font, the one of the tools is used. Returns true
    // when the player has clicked on Restart.
    [[nodiscard]] bool DrawLevelReport(const Gameplay::LevelResult& result, std::span<const Gameplay::MissionState> missions,
                                       std::string_view levelTitle, float age, ImFont* handwriting, ImFont* numberFont);
}
