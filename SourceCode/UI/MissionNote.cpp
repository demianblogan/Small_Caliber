#include "UI/MissionNote.h"

#include "UI/MissionNoteLayout.h"
#include "UI/ScreenShapes.h"

#include <glm/common.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <imgui.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <string>
#include <string_view>
#include <vector>

namespace SmallCaliber::UI
{
    namespace
    {
        using namespace Screen;
        using Entry = MissionNoteMotion::Entry;
        using Layout = MissionNoteLayout;

        constexpr glm::vec3 Ink = FromBytes(38, 50, 74);
        constexpr glm::vec3 RedInk = FromBytes(184, 38, 26);
        constexpr glm::vec3 GreenInk = FromBytes(47, 125, 50);
        constexpr float UrgentTime = 30.0f; // In seconds: then the time is red

        // A font with the height of its lines, as a part of the size of the letters: Dear ImGui measures the whole line.
        struct Font
        {
            ImFont* font;
            float lineHeight;
        };

        float MeasureWidth(const Font& font, std::string_view text, float size)
        {
            return font.font
                ->CalcTextSizeA(size * font.lineHeight, std::numeric_limits<float>::max(), 0.0f, text.data(),
                                text.data() + text.size())
                .x;
        }

        // The place is on the line on which the letters stand.
        void Write(ImDrawList& list, const View& view, const Font& font, glm::vec2 place, std::string_view text, float size,
                   ImU32 color)
        {
            const float height = size * font.lineHeight * view.scale;
            const glm::vec2 corner = view.Show(place) - glm::vec2(0.0f, font.font->GetFontBaked(height)->Ascent);
            list.AddText(font.font, height, ToVector(corner), color, text.data(), text.data() + text.size());
        }

        // How much larger a number is that has just changed: from 1 down to 0.
        float CalculateJump(const Entry& entry)
        {
            constexpr float Speed = 4.0f; // In a second

            return entry.countAge >= 0.0f ? std::exp(-Speed * entry.countAge) : 0.0f;
        }

        // A stroke of a pen that has come so far, with round ends.
        void DrawStroke(ImDrawList& list, const View& view, glm::vec2 start, glm::vec2 end, float share, float width,
                        ImU32 color)
        {
            if (share <= 0.0f)
                return;

            const ImVec2 from = ToVector(view.Show(start));
            const ImVec2 to = ToVector(view.Show(glm::mix(start, end, std::min(share, 1.0f))));
            list.AddLine(from, to, color, width * view.scale);
            list.AddCircleFilled(from, width * 0.5f * view.scale, color);
            list.AddCircleFilled(to, width * 0.5f * view.scale, color);
        }

        void DrawTick(ImDrawList& list, const View& view, glm::vec2 middle, float radius, float age, ImU32 color)
        {
            constexpr float FirstTime = 0.15f; // In seconds
            constexpr float SecondTime = 0.2f;

            const glm::vec2 corner = middle + radius * glm::vec2(-0.15f, 0.6f);
            DrawStroke(list, view, middle + radius * glm::vec2(-0.7f, 0.0f), corner, age / FirstTime, radius * 0.3f, color);
            DrawStroke(list, view, corner, middle + radius * glm::vec2(0.95f, -0.85f), (age - FirstTime) / SecondTime,
                       radius * 0.3f, color);
        }

        void DrawCross(ImDrawList& list, const View& view, glm::vec2 middle, float radius, float age, ImU32 color)
        {
            constexpr float StrokeTime = 0.15f; // In seconds

            const float reach = radius * 0.7f;
            DrawStroke(list, view, middle - reach, middle + reach, age / StrokeTime, radius * 0.3f, color);
            DrawStroke(list, view, middle + glm::vec2(reach, -reach), middle + glm::vec2(-reach, reach),
                       (age - StrokeTime) / StrokeTime, radius * 0.3f, color);
        }

        void DrawBox(ImDrawList& list, const View& view, glm::vec2 middle, float size, ImU32 color)
        {
            list.AddRect(ToVector(view.Show(middle - size * 0.5f)), ToVector(view.Show(middle + size * 0.5f)), color,
                         2.0f * view.scale, ImDrawFlags_None, size * 0.11f * view.scale);
        }

        void DrawSoftShadow(ImDrawList& list, const View& view, glm::vec2 corner, glm::vec2 size)
        {
            constexpr int LayerCount = 6;
            constexpr float LayerWidth = 2.6f;
            constexpr float Fall = 5.0f;

            for (int layer = 0; layer < LayerCount; ++layer)
            {
                const float width = static_cast<float>(layer) * LayerWidth;
                FillRectangle(list, view, corner + glm::vec2(-width, Fall - width), size + 2.0f * width, width + 2.0f,
                              ToColor(Black, 0.07f));
            }
        }

        // Torn off at the right side and below.
        void DrawPaper(ImDrawList& list, const View& view, float height)
        {
            constexpr float ToothHeight = 15.0f;
            constexpr float WaveWidth = 14.0f;
            constexpr glm::vec3 Light = FromBytes(241, 230, 200);
            constexpr glm::vec3 Dark = FromBytes(223, 205, 159);

            DrawSoftShadow(list, view, glm::vec2(0.0f), glm::vec2(Layout::Width, height));

            std::vector<glm::vec2> corners{glm::vec2(0.0f)};
            const int toothCount = std::max(4, static_cast<int>(height / ToothHeight));
            for (int tooth = 0; tooth <= toothCount; ++tooth)
                corners.emplace_back(Layout::Width + (tooth % 2 != 0 ? -3.0f : 1.0f),
                                     height * static_cast<float>(tooth) / static_cast<float>(toothCount));
            constexpr int WaveCount = static_cast<int>(Layout::Width / WaveWidth);
            for (int wave = WaveCount - 1; wave >= 0; --wave)
                corners.emplace_back(Layout::Width * static_cast<float>(wave) / static_cast<float>(WaveCount),
                                     height + 2.5f * std::sin(static_cast<float>(wave) * 2.3f) +
                                         (wave % 3 != 0 ? 0.0f : 2.5f));

            const Gradient gradient(list);
            FillConcavePolygon(list, view, corners, ToColor(White));
            gradient.Paint(view.Show(glm::vec2(0.0f)), Light, view.Show(glm::vec2(Layout::Width, height)), Dark);
        }

        void DrawHeading(ImDrawList& list, const View& view, const Font& font, const Layout::Section& section)
        {
            constexpr glm::vec3 MainColor = FromBytes(143, 32, 21);
            constexpr glm::vec3 AdditionalColor = FromBytes(107, 74, 18);
            constexpr float DashLength = 7.0f;
            constexpr float DashPitch = 13.0f;
            constexpr float DashMargin = 18.0f;

            if (section.hasDivider)
                for (float x = DashMargin; x + DashLength <= Layout::Width - DashMargin; x += DashPitch)
                    list.AddLine(ToVector(view.Show(glm::vec2(x, section.top - 2.0f))),
                                 ToVector(view.Show(glm::vec2(x + DashLength, section.top - 2.0f))),
                                 ToColor(FromBytes(95, 75, 40), 0.45f), 1.6f * view.scale);

            const std::string_view text = section.isAdditional ? "Additional Missions" : "Main Missions";
            const glm::vec3& color = section.isAdditional ? AdditionalColor : MainColor;
            Write(list, view, font, section.headingPlace, text, section.headingSize, ToColor(color));

            // Underlined by hand, so the line is a little bent.
            const float width = MeasureWidth(font, text, section.headingSize);
            const glm::vec2 start = section.headingPlace + glm::vec2(0.0f, 6.0f);
            list.AddBezierQuadratic(ToVector(view.Show(start)), ToVector(view.Show(start + glm::vec2(width * 0.5f, -3.0f))),
                                    ToVector(view.Show(start + glm::vec2(width, 0.0f))), ToColor(color, 0.6f),
                                    2.0f * view.scale);
        }

        // Shows only what a pen has written so far, from the left to the right.
        void HideUnwritten(ImDrawList& list, int firstVertex, float writtenEnd, float softness)
        {
            for (int index = firstVertex; index < list.VtxBuffer.Size; ++index)
            {
                ImDrawVert& vertex = list.VtxBuffer[index];
                const float share = std::clamp((writtenEnd - vertex.pos.x) / softness, 0.0f, 1.0f);
                const auto alpha = static_cast<float>(vertex.col >> IM_COL32_A_SHIFT);
                vertex.col = (vertex.col & ~IM_COL32_A_MASK) | (static_cast<ImU32>(alpha * share) << IM_COL32_A_SHIFT);
            }
        }

        void DrawRow(ImDrawList& list, const View& view, const Font& font, const Layout::Row& row, const Entry& entry)
        {
            constexpr float WritingStart = 0.2f; // In seconds, when the note has grown
            constexpr float WritingTime = 0.8f;
            constexpr float PaleStart = 1.5f; // After the end of the mission
            constexpr float PaleTime = 0.8f;
            constexpr float PaleAlpha = 0.55f;

            const int firstVertex = list.VtxBuffer.Size;
            const float endAge = entry.IsOver() ? *entry.endAge : 0.0f;
            const float alpha = glm::mix(1.0f, PaleAlpha, std::clamp((endAge - PaleStart) / PaleTime, 0.0f, 1.0f));
            DrawBox(list, view, row.boxPlace, row.boxSize, ToColor(Ink));
            for (std::size_t line = 0; line < row.lines.size(); ++line)
                Write(list, view, font, row.textPlace + glm::vec2(0.0f, row.lineHeight * static_cast<float>(line)),
                      row.lines[line], row.textSize, ToColor(Ink, alpha));

            if (const std::string number = entry.FormatNumber(); !number.empty())
            {
                constexpr float VisibleJump = 0.05f;
                const float jump = CalculateJump(entry);
                const bool isUrgent = !entry.IsOver() && entry.secondsLeft.has_value() && *entry.secondsLeft < UrgentTime;
                const float size = row.textSize * glm::mix(1.0f, Layout::NumberGrowth, jump);
                Write(list, view, font, glm::vec2(row.numberEnd - MeasureWidth(font, number, size), row.textPlace.y), number,
                      size, ToColor(jump > VisibleJump || isUrgent ? RedInk : Ink, alpha));
            }

            if (entry.IsOver() && entry.isFailed)
                DrawCross(list, view, row.boxPlace, row.boxSize * 0.7f, endAge, ToColor(RedInk));
            else if (entry.IsOver())
                DrawTick(list, view, row.boxPlace, row.boxSize * 0.66f, endAge, ToColor(GreenInk));

            if (const float written = (entry.appearAge - WritingStart) / WritingTime; written < 1.2f)
                HideUnwritten(list, firstVertex, view.Show(glm::vec2(Layout::Width * written, 0.0f)).x, 24.0f * view.scale);
        }

        struct BookmarkColors
        {
            glm::vec3 light;
            glm::vec3 dark;
        };

        // One cell for each mission: a number where something is counted, a box where not, and a tick or a cross when it is
        // over.
        void DrawBookmark(ImDrawList& list, const View& view, const Font& font, const std::vector<Entry>& entries,
                          bool isAdditional, float exit, float top, float height, const BookmarkColors& colors)
        {
            constexpr float Left = Layout::Width - 14.0f; // Under the note
            constexpr float FirstCell = 24.0f;
            constexpr float EndMargin = 12.0f;
            constexpr float Point = 12.0f; // How deep the end is cut
            constexpr float NumberMiddle = 0.36f;
            constexpr float CellGrowth = 0.2f;

            struct Cell
            {
                const Entry* entry;
                std::string number;
                float width;
            };

            const float size = height * 0.5f;
            const float gap = size * 0.55f;
            std::vector<Cell> cells;
            float length = FirstCell + EndMargin - gap;
            for (const Entry& entry : entries)
            {
                if (entry.isAdditional != isAdditional || entry.appearAge <= 0.0f)
                    continue;

                std::string number = entry.IsOver() ? std::string() : entry.FormatNumber();
                const float width = number.empty() ? size * 0.86f : MeasureWidth(font, number, size);
                length += width + gap;
                cells.push_back(Cell{.entry = &entry, .number = std::move(number), .width = width});
            }
            if (cells.empty())
                return;

            // Comes out from under the note.
            const View place = view.Move(glm::vec2(Left - (length + Point) * (1.0f - exit), top));
            DrawSoftShadow(list, place, glm::vec2(0.0f), glm::vec2(length + 2.0f, height));
            const std::array corners{glm::vec2(0.0f), glm::vec2(length + Point, 0.0f), glm::vec2(length, height * 0.5f),
                                     glm::vec2(length + Point, height), glm::vec2(0.0f, height)};
            const Gradient gradient(list);
            FillConcavePolygon(list, place, corners, ToColor(White));
            gradient.Paint(place.Show(glm::vec2(0.0f)), colors.light, place.Show(glm::vec2(0.0f, height)), colors.dark);

            float x = FirstCell;
            for (const Cell& cell : cells)
            {
                const glm::vec2 middle(x + cell.width * 0.5f, height * 0.5f);
                if (!cell.number.empty())
                {
                    const float grown = size * (1.0f + CellGrowth * CalculateJump(*cell.entry));
                    Write(list, place, font,
                          middle + glm::vec2(-MeasureWidth(font, cell.number, grown) * 0.5f, grown * NumberMiddle),
                          cell.number, grown, ToColor(White));
                }
                else if (!cell.entry->IsOver())
                    DrawBox(list, place, middle, cell.width, ToColor(White));
                else if (cell.entry->isFailed)
                    DrawCross(list, place, middle, size * 0.42f, *cell.entry->endAge, ToColor(White, 0.75f));
                else
                    DrawTick(list, place, middle, size * 0.42f, *cell.entry->endAge, ToColor(White));
                x += cell.width + gap;
            }
        }

        // Dear ImGui writes only straight and at whole pixels, so the finished note is moved, turned and faded as a whole.
        void MoveAll(ImDrawList& list, int firstVertex, const View& from, const View& to, float alpha)
        {
            for (int index = firstVertex; index < list.VtxBuffer.Size; ++index)
            {
                ImDrawVert& vertex = list.VtxBuffer[index];
                vertex.pos = ToVector(to.Show((glm::vec2(vertex.pos.x, vertex.pos.y) - from.origin) / from.scale));
                const auto oldAlpha = static_cast<float>(vertex.col >> IM_COL32_A_SHIFT);
                vertex.col = (vertex.col & ~IM_COL32_A_MASK) | (static_cast<ImU32>(oldAlpha * alpha) << IM_COL32_A_SHIFT);
            }
        }
    }

    void DrawMissionNote(const MissionNoteMotion& motion, ImFont* handwriting, ImFont* numberFont)
    {
        constexpr glm::vec2 ScreenSize(1920.0f, 1080.0f);
        constexpr float LargeScale = 1.5f;
        constexpr float SmallScale = 1.1f;
        constexpr float LargeTop = 40.0f;
        constexpr float ArrivalWay = 18.0f;
        constexpr glm::vec2 Corner(34.0f);
        constexpr float HiddenRest = 4.0f; // So much of the note is always seen
        constexpr float LargeAngle = -0.01f;
        constexpr float SmallAngle = -0.022f;
        constexpr BookmarkColors MainColors{FromBytes(229, 80, 60), FromBytes(185, 45, 30)};
        constexpr BookmarkColors AdditionalColors{FromBytes(76, 134, 184), FromBytes(43, 92, 138)};

        const std::vector<Entry>& entries = motion.GetEntries();
        const Font noteFont{.font = handwriting != nullptr ? handwriting : ImGui::GetFont(), .lineHeight = 1.249f};
        const Font cellFont{.font = numberFont != nullptr ? numberFont : ImGui::GetFont(), .lineHeight = 1.3f};
        const Layout layout = CreateMissionNoteLayout(entries, [&](std::string_view text, float size)
                                                      { return MeasureWidth(noteFont, text, size); });
        if (layout.sections.empty())
            return;

        const glm::vec2 screen(ImGui::GetIO().DisplaySize.x, ImGui::GetIO().DisplaySize.y);
        const float scale = std::min(screen.x / ScreenSize.x, screen.y / ScreenSize.y);
        const float flight = motion.CalculateFlight();
        const float opening = motion.CalculateOpening();

        // Drawn in the size that it has for the longest time, so the letters are sharp then.
        ImDrawList& list = *ImGui::GetBackgroundDrawList();
        const int firstVertex = list.VtxBuffer.Size;
        const View drawn{.origin = glm::vec2(0.0f), .scale = scale * (flight < 1.0f ? LargeScale : SmallScale)};
        if (flight > 0.0f)
        {
            DrawBookmark(list, drawn, cellFont, entries, false, flight, 14.0f, 40.0f, MainColors);
            DrawBookmark(list, drawn, cellFont, entries, true, flight, 60.0f, 29.0f, AdditionalColors);
        }
        DrawPaper(list, drawn, layout.height);
        for (const Layout::Section& section : layout.sections)
        {
            DrawHeading(list, drawn, noteFont, section);
            for (const Layout::Row& row : section.rows)
                DrawRow(list, drawn, noteFont, row, entries[row.entry]);
        }

        const glm::vec2 large(screen.x / scale * 0.5f - Layout::Width * LargeScale * 0.5f,
                              LargeTop + ArrivalWay * (1.0f - motion.CalculateArrival()));
        const glm::vec2 small(glm::mix(HiddenRest - Layout::Width * SmallScale, Corner.x, opening), Corner.y);
        const View shown{.origin = scale * glm::mix(large, small, flight),
                         .scale = scale * glm::mix(LargeScale, SmallScale, flight),
                         .angle = glm::mix(LargeAngle, SmallAngle * opening, flight)};
        MoveAll(list, firstVertex, drawn, shown, motion.CalculateArrival());
    }
}
