#include "UI/ScreenShapes.h"

#include <glm/common.hpp>
#include <glm/geometric.hpp>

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
}
