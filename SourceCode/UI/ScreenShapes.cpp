#include "UI/ScreenShapes.h"

#include <glm/common.hpp>
#include <glm/geometric.hpp>
#include <glm/gtc/constants.hpp>
#include <glm/mat4x4.hpp>
#include <glm/vec4.hpp>

#include <algorithm>
#include <cmath>
#include <vector>

namespace SmallCaliber::UI::Screen
{
    namespace
    {
        std::vector<ImVec2> ShowAll(const View& view, std::span<const glm::vec2> places)
        {
            std::vector<ImVec2> shown;
            for (const glm::vec2 place : places)
                shown.push_back(ToVector(view.Show(place)));

            return shown;
        }
    }

    ImU32 ToColor(const glm::vec3& color, float alpha)
    {
        return ImGui::ColorConvertFloat4ToU32(ImVec4(color.r, color.g, color.b, alpha));
    }

    ImVec2 ToVector(glm::vec2 place)
    {
        return ImVec2(place.x, place.y);
    }

    glm::vec2 View::Show(glm::vec2 place) const
    {
        const float cosine = std::cos(angle);
        const float sine = std::sin(angle);

        return origin + scale * glm::vec2(place.x * cosine - place.y * sine, place.x * sine + place.y * cosine);
    }

    View View::Move(glm::vec2 place, float growth, float turn) const
    {
        return View{.origin = Show(place), .scale = scale * growth, .angle = angle + turn};
    }

    float CalculateScale()
    {
        constexpr glm::vec2 UsualSize(1920.0f, 1080.0f);

        const ImVec2 size = ImGui::GetIO().DisplaySize;

        return std::min(size.x / UsualSize.x, size.y / UsualSize.y);
    }

    std::optional<glm::vec2> FindPlace(const Renderer::Camera& camera, float aspectRatio, const glm::vec3& point)
    {
        const glm::vec4 place = Renderer::CalculateViewProjection(camera, aspectRatio) * glm::vec4(point, 1.0f);
        if (place.w <= camera.nearDistance)
            return std::nullopt;

        const ImVec2 size = ImGui::GetIO().DisplaySize;

        return (glm::vec2(place.x, -place.y) / place.w * 0.5f + 0.5f) * glm::vec2(size.x, size.y);
    }

    Gradient::Gradient(ImDrawList& list)
        : m_list(&list)
        , m_firstVertex(list.VtxBuffer.Size)
    {}

    void Gradient::Paint(glm::vec2 start, const glm::vec3& startColor, glm::vec2 end, const glm::vec3& endColor) const
    {
        const glm::vec2 way = end - start;
        for (int index = m_firstVertex; index < m_list->VtxBuffer.Size; ++index)
        {
            ImDrawVert& vertex = m_list->VtxBuffer[index];
            const glm::vec2 place(vertex.pos.x, vertex.pos.y);
            const float share = std::clamp(glm::dot(place - start, way) / glm::dot(way, way), 0.0f, 1.0f);
            const ImU32 color = ToColor(glm::mix(startColor, endColor, share), 0.0f);
            vertex.col = (vertex.col & IM_COL32_A_MASK) | (color & ~IM_COL32_A_MASK);
        }
    }

    void FillRectangle(ImDrawList& list, const View& view, glm::vec2 corner, glm::vec2 size, float radius, ImU32 color)
    {
        list.AddRectFilled(ToVector(view.Show(corner)), ToVector(view.Show(corner + size)), color, radius * view.scale);
    }

    void FillPolygon(ImDrawList& list, const View& view, std::span<const glm::vec2> corners, ImU32 color)
    {
        const std::vector<ImVec2> places = ShowAll(view, corners);
        list.AddConvexPolyFilled(places.data(), static_cast<int>(places.size()), color);
    }

    void FillConcavePolygon(ImDrawList& list, const View& view, std::span<const glm::vec2> corners, ImU32 color)
    {
        const std::vector<ImVec2> places = ShowAll(view, corners);
        list.AddConcavePolyFilled(places.data(), static_cast<int>(places.size()), color);
    }

    void WriteNumber(ImDrawList& list, const View& view, glm::vec2 place, const std::string& text, float height,
                     const NumberLook& look, ImFont* font)
    {
        constexpr int EdgeCopyCount = 16;
        constexpr float EdgeWidth = 0.12f;     // Of the height
        constexpr float LineHeight = 1.3f;     // Of Tektur: Dear ImGui measures the whole line and not the letters
        constexpr float DigitMiddle = 0.36f;   // Above the line on which they stand
        constexpr float CopiesPerPlace = 6.0f; // So many copies lie over each other at most places of the edge

        ImFont* usedFont = font != nullptr ? font : ImGui::GetFont();
        const float size = height * LineHeight * view.scale;
        const float ascent = usedFont->GetFontBaked(size)->Ascent;
        const glm::vec2 corner = view.Show(place) + glm::vec2(0.0f, height * DigitMiddle * view.scale - ascent);
        const auto write = [&](glm::vec2 shift, ImU32 color)
        { list.AddText(usedFont, size, ToVector(corner + shift), color, text.c_str()); };

        const float edge = height * EdgeWidth * view.scale;
        const float edgeOpacity = 1.0f - std::pow(1.0f - look.opacity, 1.0f / CopiesPerPlace);
        for (int copy = 0; copy < EdgeCopyCount; ++copy)
        {
            const float angle = glm::two_pi<float>() * static_cast<float>(copy) / static_cast<float>(EdgeCopyCount);
            write(edge * glm::vec2(std::cos(angle), std::sin(angle)), ToColor(look.edgeColor, edgeOpacity));
        }
        write(glm::vec2(0.0f), ToColor(look.color, look.opacity));
    }
}
