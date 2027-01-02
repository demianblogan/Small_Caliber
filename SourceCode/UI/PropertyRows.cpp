#include "UI/PropertyRows.h"

#include <glm/gtc/color_space.hpp>
#include <glm/gtc/type_ptr.hpp>
#include <imgui.h>

#include <algorithm>
#include <cmath>
#include <type_traits>

namespace SmallCaliber::UI
{
    namespace
    {
        // Labels of Dear ImGui are also names of its widgets, and ## hides them: the row has written the name already.
        constexpr const char* HiddenName = "##Value";

        template <typename Number>
        bool DrawNumber(const char* name, Number& value, const NumberLimits& limits, const char* tooltip)
        {
            constexpr bool IsWhole = std::is_same_v<Number, int>;
            constexpr float PullShare = 0.1f; // Of a step for every pixel

            const Number before = value;
            const float buttonSize = ImGui::GetFrameHeight();
            const float distance = ImGui::GetStyle().ItemInnerSpacing.x;
            const bool hasLimits = limits.max > limits.min;
            const ImGuiSliderFlags flags = hasLimits ? ImGuiSliderFlags_AlwaysClamp : ImGuiSliderFlags_None;
            const auto min = static_cast<Number>(limits.min);
            const auto max = static_cast<Number>(limits.max);
            const auto step = static_cast<Number>(limits.step);

            ImGui::PushID(name);
            DrawRowName(name, tooltip);
            ImGui::PushItemFlag(ImGuiItemFlags_ButtonRepeat, true);
            if (ImGui::Button("-", ImVec2(buttonSize, buttonSize)))
                value -= step;
            ImGui::SameLine(0.0f, distance);
            ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x - buttonSize - distance);
            if constexpr (IsWhole)
                ImGui::DragInt(HiddenName, &value, limits.step * PullShare, min, max, limits.format, flags);
            else
                ImGui::DragFloat(HiddenName, &value, limits.step * PullShare, min, max, limits.format, flags);
            if (ImGui::IsItemHovered() || (ImGui::IsItemActive() && !ImGui::GetIO().WantTextInput))
                ImGui::SetMouseCursor(ImGuiMouseCursor_ResizeEW);
            ImGui::SetItemTooltip("Pull it left or right, or click and type");
            ImGui::SameLine(0.0f, distance);
            if (ImGui::Button("+", ImVec2(buttonSize, buttonSize)))
                value += step;
            ImGui::PopItemFlag();
            ImGui::PopID();

            if (hasLimits)
                value = std::clamp(value, min, max);

            return value != before;
        }
    }

    void DrawRowName(const char* name, const char* tooltip)
    {
        constexpr float NameShare = 0.54f;    // Of the width of the window
        constexpr float MinValueWidth = 8.7f; // In heights of the text. In a narrow window the name gets less than its share

        const float width = ImGui::GetWindowContentRegionMax().x;
        const float valueStart = ImGui::GetStyle().WindowPadding.x +
                                 std::min(width * NameShare, std::max(width - ImGui::GetFontSize() * MinValueWidth, 0.0f));

        // A name that is too long must not lie under the value.
        const ImVec2 corner = ImGui::GetWindowPos();
        ImGui::PushClipRect(
            corner, ImVec2(corner.x + valueStart - ImGui::GetStyle().ItemInnerSpacing.x, corner.y + ImGui::GetWindowHeight()),
            true);
        ImGui::AlignTextToFramePadding();
        ImGui::TextUnformatted(name);
        ImGui::PopClipRect();
        if (tooltip != nullptr)
            ImGui::SetItemTooltip("%s", tooltip);
        ImGui::SameLine(valueStart);
        ImGui::SetNextItemWidth(-1.0f);
    }

    bool DrawNumberRow(const char* name, float& value, const NumberLimits& limits, const char* tooltip)
    {
        return DrawNumber(name, value, limits, tooltip);
    }

    bool DrawNumberRow(const char* name, int& value, const NumberLimits& limits, const char* tooltip)
    {
        return DrawNumber(name, value, limits, tooltip);
    }

    void DrawSliderRow(const char* name, float& value, float min, float max, const char* format)
    {
        ImGui::PushID(name);
        DrawRowName(name);
        ImGui::SliderFloat(HiddenName, &value, min, max, format, ImGuiSliderFlags_AlwaysClamp);
        ImGui::PopID();
    }

    void DrawSliderRow(const char* name, int& value, int min, int max, const char* format)
    {
        ImGui::PushID(name);
        DrawRowName(name);
        ImGui::SliderInt(HiddenName, &value, min, max, format, ImGuiSliderFlags_AlwaysClamp);
        ImGui::PopID();
    }

    bool DrawCheckboxRow(const char* name, bool& value, const char* tooltip)
    {
        ImGui::PushID(name);
        DrawRowName(name, tooltip);
        const bool isChanged = ImGui::Checkbox(HiddenName, &value);
        ImGui::PopID();

        return isChanged;
    }

    bool DrawColorRow(const char* name, glm::vec3& color)
    {
        ImGui::PushID(name);
        DrawRowName(name);

        // The window shows colors as they are on the screen, but light is counted in linear numbers.
        glm::vec3 screenColor = glm::convertLinearToSRGB(color);
        const bool isChanged = ImGui::ColorEdit3(HiddenName, glm::value_ptr(screenColor), ImGuiColorEditFlags_NoInputs);
        if (isChanged)
            color = glm::convertSRGBToLinear(screenColor);
        ImGui::PopID();

        return isChanged;
    }
}
