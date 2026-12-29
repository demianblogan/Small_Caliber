#include "Editor/LevelPainter.h"

#include <glm/vec4.hpp>

#include <vector>

namespace SmallCaliber::Editor
{
    glm::vec2 FindMouse()
    {
        const ImVec2 position = ImGui::GetIO().MousePos;
        const ImVec2 size = ImGui::GetIO().DisplaySize;
        if (!ImGui::IsMousePosValid() || size.x <= 0.0f || size.y <= 0.0f)
            return glm::vec2(0.0f);

        return glm::vec2(position.x / size.x * 2.0f - 1.0f, 1.0f - position.y / size.y * 2.0f);
    }

    LevelPainter::LevelPainter(const Renderer::Camera& camera, float aspectRatio)
        : m_toPicture(Renderer::CalculateViewProjection(camera, aspectRatio))
    {}

    std::optional<ImVec2> LevelPainter::FindPlace(const glm::vec3& point) const
    {
        constexpr float MinDistance = 0.1f;

        const glm::vec4 place = m_toPicture * glm::vec4(point, 1.0f);
        if (place.w < MinDistance)
            return std::nullopt;

        const ImVec2 size = ImGui::GetIO().DisplaySize;

        return ImVec2((place.x / place.w + 1.0f) * 0.5f * size.x, (1.0f - place.y / place.w) * 0.5f * size.y);
    }

    void LevelPainter::DrawOutline(std::span<const glm::vec3> points, ImU32 color, float width) const
    {
        std::vector<ImVec2> places;
        for (const glm::vec3& point : points)
        {
            const std::optional<ImVec2> place = FindPlace(point);
            if (!place.has_value())
                return;

            places.push_back(*place);
        }

        ImGui::GetBackgroundDrawList()->AddPolyline(places.data(), static_cast<int>(places.size()), color, ImDrawFlags_Closed,
                                                    ImGui::GetFontSize() * width);
    }

    void LevelPainter::DrawText(ImVec2 place, const char* text)
    {
        ImDrawList* drawList = ImGui::GetBackgroundDrawList();
        for (const float x : {-1.0f, 1.0f})
            for (const float y : {-1.0f, 1.0f})
                drawList->AddText(ImVec2(place.x + x, place.y + y), IM_COL32_BLACK, text);
        drawList->AddText(place, IM_COL32_WHITE, text);
    }
}
