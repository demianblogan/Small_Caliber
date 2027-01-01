#pragma once

#include "UI/ScreenShapes.h"

#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <imgui.h>

#include <string_view>

// What is written and drawn on sheets of paper: the note with the missions and the report at the end of a level.
namespace SmallCaliber::UI::Screen
{
    inline constexpr glm::vec3 Ink = FromBytes(38, 50, 74);
    inline constexpr glm::vec3 RedInk = FromBytes(184, 38, 26);
    inline constexpr glm::vec3 GreenInk = FromBytes(47, 125, 50);
    inline constexpr glm::vec3 DarkRedInk = FromBytes(143, 32, 21);
    inline constexpr glm::vec3 BrownInk = FromBytes(107, 74, 18);

    // A font with the height of its lines, as a part of the size of the letters: Dear ImGui measures the whole line.
    struct Font
    {
        ImFont* font;
        float lineHeight;
    };

    // Pangolin and Tektur. Without a font, the one of the tools is used.
    [[nodiscard]] Font UseHandwriting(ImFont* font);
    [[nodiscard]] Font UseNumberFont(ImFont* font);

    [[nodiscard]] float MeasureWidth(const Font& font, std::string_view text, float size);

    // The place is on the line on which the letters stand. A turned view does not turn the text, see MoveDrawn().
    void Write(ImDrawList& list, const View& view, const Font& font, glm::vec2 place, std::string_view text, float size,
               ImU32 color);

    // A stroke of a pen that has come so far, with round ends.
    void DrawStroke(ImDrawList& list, const View& view, glm::vec2 start, glm::vec2 end, float share, float width, ImU32 color);

    // Both are drawn by hand in a moment. The age is in seconds.
    void DrawTick(ImDrawList& list, const View& view, glm::vec2 middle, float radius, float age, ImU32 color);
    void DrawCross(ImDrawList& list, const View& view, glm::vec2 middle, float radius, float age, ImU32 color);

    void DrawBox(ImDrawList& list, const View& view, glm::vec2 middle, float size, ImU32 color);
    void DrawSoftShadow(ImDrawList& list, const View& view, glm::vec2 corner, glm::vec2 size);

    // Torn off at the right side and below. The upper left corner is the origin of the view.
    void DrawPaper(ImDrawList& list, const View& view, glm::vec2 size);

    // Gives shapes the color that a sheet of this size has under them.
    void PaintLikePaper(const Gradient& gradient, const View& view, glm::vec2 size);

    // A dashed line between two parts of the text.
    void DrawPaperDivider(ImDrawList& list, const View& view, glm::vec2 start, float length);

    // Underlined. The place is like that of Write().
    void DrawPaperHeading(ImDrawList& list, const View& view, const Font& font, glm::vec2 place, std::string_view text,
                          float size, const glm::vec3& color);

    // Dear ImGui writes only straight and at whole pixels. So a finished drawing is moved, turned and faded as a whole:
    // everything since this vertex, which was drawn with the first view, looks as if drawn with the second one.
    void MoveDrawn(ImDrawList& list, int firstVertex, const View& from, const View& to, float alpha);
}
