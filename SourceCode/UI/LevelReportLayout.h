#pragma once

#include "Gameplay/Missions.h"
#include "UI/MissionNoteLayout.h"

#include <glm/vec2.hpp>

#include <cstddef>
#include <span>
#include <string>
#include <vector>

namespace SmallCaliber::UI
{
    // Where everything stands on the report at the end of a level. All places are in pixels of a screen that is 1080 pixels
    // high, from the top left corner of the sheet. The places of texts are on the line on which the letters stand.
    struct LevelReportLayout
    {
        static constexpr float Width = 780.0f;
        static constexpr float Margin = 56.0f;
        static constexpr float StatisticPitch = 47.0f;
        static constexpr int StatisticCount = 4;

        struct Row
        {
            std::size_t mission = 0;  // Its number in the list
            glm::vec2 boxPlace{0.0f}; // The middle of the box for the tick
            float boxSize = 0.0f;
            glm::vec2 textPlace{0.0f}; // Of the first line
            float textSize = 0.0f;
            float lineHeight = 0.0f;
            std::vector<std::string> lines;
        };

        // The main missions or the additional ones.
        struct Section
        {
            bool isAdditional = false;
            glm::vec2 headingPlace{0.0f};
            float headingSize = 0.0f;
            std::vector<Row> rows;
            float dividerTop = 0.0f; // Below the rows
        };

        std::vector<Section> sections; // None of them is empty
        float firstStatistic = 0.0f;
        float endTop = 0.0f; // Of the stars, or of what stands there when the level is lost
        float height = 0.0f;
    };

    // Leaves out the missions that the player has never learned of.
    [[nodiscard]] LevelReportLayout CreateLevelReportLayout(std::span<const Gameplay::MissionState> missions,
                                                            const MeasureText& measure);
}
