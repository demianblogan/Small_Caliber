#include "Editor/Inspector.h"

#include "Editor/PanelEdge.h"
#include "Platform/InterfaceLook.h"
#include "UI/EditorSettings.h"
#include "UI/Windows.h"

#include <imgui.h>
#include <imgui_internal.h> // For a panel that other windows leave free

#include <algorithm>
#include <cmath>

namespace SmallCaliber::Editor
{
    namespace
    {
        // Every tool draws the panel, and there is only one, as there is only one Dear ImGui.
        int shownWidth = UI::EditorSettings::UsualInspectorWidth;
    }

    void SetInspectorWidth(int width) noexcept
    {
        shownWidth = width;
    }

    int GetInspectorWidth() noexcept
    {
        return shownWidth;
    }

    bool BeginInspector(std::string_view name, std::string_view description)
    {
        using UI::EditorSettings;

        constexpr float NameSize = 1.25f; // Of the ordinary text

        // In a smaller window the level should still be seen beside the panel.
        constexpr float MaxShare = 0.6f;

        const ImGuiViewport* viewport = ImGui::GetMainViewport();
        const float unit = ImGui::GetFontSize() / 100.0f;
        const float min = unit * EditorSettings::MinInspectorWidth;
        const float max = std::max(std::min(viewport->Size.x * MaxShare, unit * EditorSettings::MaxInspectorWidth), min);
        float width = std::clamp(unit * static_cast<float>(shownWidth), min, max);
        if (!ImGui::BeginViewportSideBar("Inspector", ImGui::GetMainViewport(), ImGuiDir_Right, std::ceil(width),
                                         ImGuiWindowFlags_NoSavedSettings))
            return false;

        DrawPanelShadow(ImGuiDir_Right);
        if (const PanelPull pull = DrawPanelEdge(ImGuiDir_Right, width, min, max); pull.isReset)
            shownWidth = EditorSettings::UsualInspectorWidth;
        else if (pull.isChanged)
            shownWidth = std::clamp(static_cast<int>(std::lround(width / unit)), EditorSettings::MinInspectorWidth,
                                    EditorSettings::MaxInspectorWidth);

        ImGui::PushFont(Platform::GetHeadingFont(), ImGui::GetStyle().FontSizeBase * NameSize);
        ImGui::TextUnformatted(name.data(), name.data() + name.size());
        ImGui::PopFont();
        if (!description.empty())
            ImGui::TextDisabled("%.*s", static_cast<int>(description.size()), description.data());
        ImGui::Spacing();

        return true;
    }

    void EndInspector()
    {
        ImGui::End();
    }

    bool BeginSection(const char* name)
    {
        return UI::DrawSectionHeading(name);
    }

    void DrawSubheading(const char* name)
    {
        constexpr float Size = 1.12f; // Of the ordinary text

        ImGui::Spacing();
        ImGui::PushFont(Platform::GetHeadingFont(), ImGui::GetStyle().FontSizeBase * Size);
        ImGui::AlignTextToFramePadding();
        ImGui::TextUnformatted(name);
        const ImVec2 low = ImGui::GetItemRectMin();
        const ImVec2 high = ImGui::GetItemRectMax();
        ImGui::PopFont();

        const float middle = std::round((low.y + high.y) * 0.5f);
        const float start = high.x + ImGui::GetStyle().ItemSpacing.x;
        const float end = ImGui::GetWindowPos().x + ImGui::GetWindowContentRegionMax().x;
        if (end > start)
            ImGui::GetWindowDrawList()->AddLine(ImVec2(start, middle), ImVec2(end, middle),
                                                ImGui::GetColorU32(ImGuiCol_Separator));
    }

    bool DrawTextChoice(int number, const char* text, bool isChosen, ImU32 color)
    {
        const float width = ImGui::GetContentRegionAvail().x;
        const ImVec2 start = ImGui::GetCursorScreenPos();
        const ImVec2 size = ImGui::CalcTextSize(text, nullptr, false, width);

        // A line that can be clicked cannot break its text by itself.
        ImGui::PushID(number);
        const bool isClicked = ImGui::Selectable("##Choice", isChosen, ImGuiSelectableFlags_None, ImVec2(width, size.y));
        ImGui::PopID();
        ImGui::GetWindowDrawList()->AddText(ImGui::GetFont(), ImGui::GetFontSize(), start, color, text, nullptr, width);

        return isClicked;
    }

    void DrawKeys(const char* text)
    {
        ImGui::Spacing();
        ImGui::PushStyleColor(ImGuiCol_Text, ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled));
        ImGui::TextWrapped("%s", text);
        ImGui::PopStyleColor();
    }
}
