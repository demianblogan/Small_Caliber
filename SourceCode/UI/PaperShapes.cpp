#include "UI/PaperShapes.h"

#include <glm/common.hpp>
#include <glm/vec3.hpp>

#include <algorithm>
#include <cmath>
#include <limits>
#include <vector>

namespace SmallCaliber::UI::Screen
{
    Font UseHandwriting(ImFont* font)
    {
        return Font{.font = font != nullptr ? font : ImGui::GetFont(), .lineHeight = 1.249f};
    }

    Font UseNumberFont(ImFont* font)
    {
        return Font{.font = font != nullptr ? font : ImGui::GetFont(), .lineHeight = 1.3f};
    }

    float MeasureWidth(const Font& font, std::string_view text, float size)
    {
        return font.font
            ->CalcTextSizeA(size * font.lineHeight, std::numeric_limits<float>::max(), 0.0f, text.data(),
                            text.data() + text.size())
            .x;
    }

    void Write(ImDrawList& list, const View& view, const Font& font, glm::vec2 place, std::string_view text, float size,
               ImU32 color)
    {
        const float height = size * font.lineHeight * view.scale;
        const glm::vec2 corner = view.Show(place) - glm::vec2(0.0f, font.font->GetFontBaked(height)->Ascent);
        list.AddText(font.font, height, ToVector(corner), color, text.data(), text.data() + text.size());
    }

    void PaintLikePaper(const Gradient& gradient, const View& view, glm::vec2 size)
    {
        constexpr glm::vec3 Light = FromBytes(241, 230, 200);
        constexpr glm::vec3 Dark = FromBytes(223, 205, 159);

        gradient.Paint(view.Show(glm::vec2(0.0f)), Light, view.Show(size), Dark);
    }

    void DrawStroke(ImDrawList& list, const View& view, glm::vec2 start, glm::vec2 end, float share, float width, ImU32 color)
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

    void DrawPaper(ImDrawList& list, const View& view, glm::vec2 size)
    {
        constexpr float ToothHeight = 15.0f;
        constexpr float WaveWidth = 14.0f;

        DrawSoftShadow(list, view, glm::vec2(0.0f), size);

        std::vector<glm::vec2> corners{glm::vec2(0.0f)};
        const int toothCount = std::max(4, static_cast<int>(size.y / ToothHeight));
        for (int tooth = 0; tooth <= toothCount; ++tooth)
            corners.emplace_back(size.x + (tooth % 2 != 0 ? -3.0f : 1.0f),
                                 size.y * static_cast<float>(tooth) / static_cast<float>(toothCount));
        const int waveCount = static_cast<int>(size.x / WaveWidth);
        for (int wave = waveCount - 1; wave >= 0; --wave)
            corners.emplace_back(size.x * static_cast<float>(wave) / static_cast<float>(waveCount),
                                 size.y + 2.5f * std::sin(static_cast<float>(wave) * 2.3f) + (wave % 3 != 0 ? 0.0f : 2.5f));

        const Gradient gradient(list);
        FillConcavePolygon(list, view, corners, ToColor(White));
        PaintLikePaper(gradient, view, size);
    }

    void DrawPaperDivider(ImDrawList& list, const View& view, glm::vec2 start, float length)
    {
        constexpr float DashLength = 7.0f;
        constexpr float DashPitch = 13.0f;

        for (float x = 0.0f; x + DashLength <= length; x += DashPitch)
            list.AddLine(ToVector(view.Show(start + glm::vec2(x, 0.0f))),
                         ToVector(view.Show(start + glm::vec2(x + DashLength, 0.0f))), ToColor(FromBytes(95, 75, 40), 0.45f),
                         1.6f * view.scale);
    }

    void DrawPaperHeading(ImDrawList& list, const View& view, const Font& font, glm::vec2 place, std::string_view text,
                          float size, const glm::vec3& color)
    {
        Write(list, view, font, place, text, size, ToColor(color));

        // Underlined by hand, so the line is a little bent.
        const float width = MeasureWidth(font, text, size);
        const glm::vec2 start = place + glm::vec2(0.0f, 6.0f);
        list.AddBezierQuadratic(ToVector(view.Show(start)), ToVector(view.Show(start + glm::vec2(width * 0.5f, -3.0f))),
                                ToVector(view.Show(start + glm::vec2(width, 0.0f))), ToColor(color, 0.6f), 2.0f * view.scale);
    }

    void MoveDrawn(ImDrawList& list, int firstVertex, const View& from, const View& to, float alpha)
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
