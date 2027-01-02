#include "Editor/PanelEdge.h"

#include <imgui_internal.h> // For an edge that can be pulled

#include <algorithm>

namespace SmallCaliber::Editor
{
    void DrawPanelShadow(ImGuiDir side)
    {
        constexpr float Width = 0.6f; // In heights of the text
        constexpr ImU32 Dark = IM_COL32(0, 0, 0, 110);
        constexpr ImU32 Clear = IM_COL32(0, 0, 0, 0);

        const float width = ImGui::GetFontSize() * Width;
        const ImVec2 corner = ImGui::GetWindowPos();
        const ImVec2 end(corner.x + ImGui::GetWindowWidth(), corner.y + ImGui::GetWindowHeight());
        ImDrawList* const drawList = ImGui::GetBackgroundDrawList();
        if (side == ImGuiDir_Right)
            drawList->AddRectFilledMultiColor(ImVec2(corner.x - width, corner.y), ImVec2(corner.x, end.y), Clear, Dark, Dark,
                                              Clear);
        else if (side == ImGuiDir_Down)
            drawList->AddRectFilledMultiColor(ImVec2(corner.x, corner.y - width), ImVec2(end.x, corner.y), Clear, Clear, Dark,
                                              Dark);
        else
            drawList->AddRectFilledMultiColor(ImVec2(corner.x, end.y), ImVec2(end.x, end.y + width), Dark, Dark, Clear, Clear);
    }

    PanelPull DrawPanelEdge(ImGuiDir side, float& size, float min, float max)
    {
        constexpr float Thickness = 0.12f; // In heights of the text
        constexpr float Reach = 0.35f;     // It is easier to hit than it looks

        const float thickness = ImGui::GetFontSize() * Thickness;
        const ImVec2 corner = ImGui::GetWindowPos();
        const ImVec2 end(corner.x + ImGui::GetWindowWidth(), corner.y + ImGui::GetWindowHeight());
        const ImGuiAxis axis = side == ImGuiDir_Right ? ImGuiAxis_X : ImGuiAxis_Y;
        const ImRect edge = axis == ImGuiAxis_X ? ImRect(corner, ImVec2(corner.x + thickness, end.y))
                                                : ImRect(corner, ImVec2(end.x, corner.y + thickness));

        // The edge lies in the margin of the window, where nothing else is drawn.
        ImGui::PushClipRect(corner, end, false);
        float rest = std::max(max - size, 0.0f);
        const float before = size;
        ImGui::SplitterBehavior(edge, ImGui::GetID("Edge"), axis, &rest, &size, 0.0f, min, ImGui::GetFontSize() * Reach);
        const bool isReset = ImGui::IsItemHovered() && ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left);
        if (isReset)
            ImGui::ClearActiveID(); // Otherwise the edge would jump back to the mouse, which still holds it
        ImGui::PopClipRect();

        return PanelPull{.isChanged = size != before, .isReset = isReset};
    }
}
