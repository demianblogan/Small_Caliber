#pragma once

#include "UI/MissionNoteMotion.h"

#include <glm/vec2.hpp>

#include <cstddef>
#include <functional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace SmallCaliber::UI
{
    // The width of a text in the font of the note, for letters of this size.
    using MeasureText = std::function<float(std::string_view text, float size)>;

    // Divides a text between its words, so that no line is wider than the room. A word that is too long itself is divided,
    // too.
    [[nodiscard]] std::vector<std::string> BreakText(std::string_view text, float size, float room,
                                                     const MeasureText& measure);

    // Where everything stands on the note. All places are in pixels of a screen that is 1080 pixels high, from the top left
    // corner of the note.
    struct MissionNoteLayout
    {
        static constexpr float Width = 430.0f;
        static constexpr float Margin = 22.0f;
        static constexpr float NumberGrowth = 1.25f; // A number that has just changed is so much larger

        struct Row
        {
            std::size_t entry = 0; // Its number in the list
            float top = 0.0f;
            float height = 0.0f;
            glm::vec2 boxPlace{0.0f}; // The middle of the box for the tick
            float boxSize = 0.0f;
            glm::vec2 textPlace{0.0f}; // Where the first line begins, on the line on which the letters stand
            float textSize = 0.0f;
            float lineHeight = 0.0f;
            std::vector<std::string> lines;
            float numberEnd = 0.0f; // The number ends here, on the first line
        };

        // The main missions or the additional ones.
        struct Section
        {
            bool isAdditional = false;
            bool hasDivider = false;
            float top = 0.0f;
            glm::vec2 headingPlace{0.0f}; // Like textPlace
            float headingSize = 0.0f;
            std::vector<Row> rows;
        };

        float height = 0.0f;
        std::vector<Section> sections; // None of them is empty
    };

    // The note grows while it makes room for a new mission.
    [[nodiscard]] MissionNoteLayout CreateMissionNoteLayout(std::span<const MissionNoteMotion::Entry> entries,
                                                            const MeasureText& measure);
}
