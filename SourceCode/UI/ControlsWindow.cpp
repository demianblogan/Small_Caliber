#include "UI/ControlsWindow.h"

#include "UI/Windows.h"

#include <glm/common.hpp>
#include <glm/geometric.hpp>
#include <glm/vec2.hpp>
#include <imgui.h>

namespace SmallCaliber::UI
{
    namespace
    {
        // One stick: its name, its picture and the slider of its dead zone.
        void DrawStick(const char* name, const glm::vec2& stick, int& deadZonePercent)
        {
            const float deadZone = static_cast<float>(deadZonePercent) / 100.0f;
            const glm::vec2 usedStick = Input::ApplyDeadZone(stick, deadZone);
            const bool isUsed = usedStick != glm::vec2(0.0f);

            const float width = ImGui::GetFontSize() * 10.0f;
            const float dotRadius = ImGui::GetFontSize() * 0.3f;
            const float radius = width * 0.5f - dotRadius;

            const ImU32 lineColor = ImGui::GetColorU32(ImGuiCol_TextDisabled);
            const ImU32 zoneColor = ImGui::GetColorU32(ImGuiCol_Button);
            const ImU32 stickColor = ImGui::GetColorU32(isUsed ? ImGuiCol_CheckMark : ImGuiCol_Text);

            ImGui::PushID(name);
            // The slider of the left stick moves the text of the next column down. With this, both names are equally low.
            ImGui::AlignTextToFramePadding();
            ImGui::TextUnformatted(name);

            const ImVec2 corner = ImGui::GetCursorScreenPos();
            const ImVec2 middle(corner.x + width * 0.5f, corner.y + width * 0.5f);
            // Many sticks reach farther than the circle on the diagonals. On the screen Y points down.
            const glm::vec2 place = stick / glm::max(glm::length(stick), 1.0f) * radius;
            const ImVec2 dot(middle.x + place.x, middle.y - place.y);

            ImDrawList* drawList = ImGui::GetWindowDrawList();
            drawList->AddCircleFilled(middle, radius * deadZone, zoneColor);
            drawList->AddCircle(middle, radius, lineColor);
            drawList->AddLine(middle, dot, stickColor);
            drawList->AddCircleFilled(dot, dotRadius, stickColor);
            ImGui::Dummy(ImVec2(width, width));

            // What the game gets after the dead zone.
            ImGui::Text("Used: %.0f%%", static_cast<double>(glm::length(usedStick) * 100.0f));

            // What follows "##" is not shown.
            ImGui::SetNextItemWidth(width);
            ImGui::SliderInt("##DeadZone", &deadZonePercent, ControlSettings::MinDeadZone, ControlSettings::MaxDeadZone,
                             "Dead zone %d%%", ImGuiSliderFlags_AlwaysClamp);
            ImGui::PopID();
        }
    }

    void ControlsWindow::Toggle() noexcept
    {
        m_isVisible = !m_isVisible;
    }

    bool ControlsWindow::IsVisible() const noexcept
    {
        return m_isVisible;
    }

    void ControlsWindow::Draw(ControlSettings& settings, const Input::Gamepad& gamepad)
    {
        if (!m_isVisible)
            return;

        // At first in the lower right corner, where no other window is.
        const float distance = ImGui::GetFontSize();
        const ImVec2 size = ImGui::GetMainViewport()->Size;
        ImGui::SetNextWindowPos(ImVec2(size.x - distance, size.y - distance), ImGuiCond_FirstUseEver, ImVec2(1.0f, 1.0f));

        if (BeginWindow("Controls", &m_isVisible, ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoCollapse))
        {
            ImGui::SeparatorText(gamepad.isConnected ? "Gamepad" : "Gamepad: not connected");
            if (ImGui::BeginTable("Sticks", 2, ImGuiTableFlags_SizingFixedFit))
            {
                ImGui::TableNextColumn();
                DrawStick("Left: drive", gamepad.leftStick, settings.leftDeadZone);
                ImGui::TableNextColumn();
                DrawStick("Right: aim", gamepad.rightStick, settings.rightDeadZone);
                ImGui::EndTable();
            }
            ImGui::Separator();

            // The changes are saved by themselves, as in the window Gameplay.
            const ControlSettings defaults;
            ImGui::BeginDisabled(settings == defaults);
            if (ImGui::Button("Reset to defaults"))
                settings = defaults;
            ImGui::EndDisabled();
        }
        EndWindow();
    }
}
