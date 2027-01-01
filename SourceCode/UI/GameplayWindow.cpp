#include "UI/GameplayWindow.h"

#include "Gameplay/AimMarks.h"

#include <glm/vec3.hpp>
#include <imgui.h>

#include <cstddef>
#include <span>
#include <string_view>

namespace SmallCaliber::UI
{
    namespace
    {
        // Every name in the list has the color that GetNameColor returns for its value.
        template <typename Enum, typename GetNameColor>
        void DrawChoice(const char* label, std::span<const std::string_view> names, Enum& value, GetNameColor getNameColor)
        {
            const auto drawColored = [&getNameColor](Enum item, auto draw)
            {
                ImGui::PushStyleColor(ImGuiCol_Text, getNameColor(item));
                const bool result = draw();
                ImGui::PopStyleColor();

                return result;
            };

            // The label has the usual color, so it is drawn by itself. What follows "##" is not shown. data() ends with a zero
            // here, because the names are string literals.
            ImGui::PushID(label);
            const char* current = names[static_cast<std::size_t>(value)].data();
            if (drawColored(value, [current] { return ImGui::BeginCombo("##Choice", current); }))
            {
                for (std::size_t index = 0; index < names.size(); ++index)
                {
                    const auto item = static_cast<Enum>(index);
                    const char* name = names[index].data();
                    const bool isChosen = item == value;
                    if (drawColored(item, [name, isChosen] { return ImGui::Selectable(name, isChosen); }))
                        value = item;
                }

                ImGui::EndCombo();
            }
            ImGui::PopID();

            ImGui::SameLine(0.0f, ImGui::GetStyle().ItemInnerSpacing.x);
            ImGui::TextUnformatted(label);
        }

        template <typename Enum>
        void DrawChoice(const char* label, std::span<const std::string_view> names, Enum& value)
        {
            DrawChoice(label, names, value, [](Enum) { return ImGui::GetStyleColorVec4(ImGuiCol_Text); });
        }

        void DrawAimSettings(Gameplay::AimSettings& aim)
        {
            using Gameplay::AimSettings;

            const auto getColor = [](Gameplay::AimColor item)
            {
                const glm::vec3 color = Gameplay::GetColor(item);

                return ImVec4(color.r, color.g, color.b, 1.0f);
            };

            ImGui::PushItemWidth(ImGui::GetFontSize() * 11.0f);
            DrawChoice("Aim Shape", Gameplay::AimShapeNames, aim.shape);
            DrawChoice("Aim Position", Gameplay::AimPositionNames, aim.position);
            DrawChoice("Aim Color", Gameplay::AimColorNames, aim.color, getColor);
            ImGui::SliderInt("Aim Size", &aim.size, AimSettings::MinSize, AimSettings::MaxSize, "%d%%",
                             ImGuiSliderFlags_AlwaysClamp);
            DrawChoice("Barrel Line", Gameplay::BarrelLineNames, aim.line);
            ImGui::PopItemWidth();
        }
    }

    void GameplayWindow::Toggle() noexcept
    {
        m_isVisible = !m_isVisible;
    }

    bool GameplayWindow::IsVisible() const noexcept
    {
        return m_isVisible;
    }

    void GameplayWindow::Draw(GameplaySettings& settings)
    {
        if (!m_isVisible)
            return;

        // At first in the lower left corner: the window Player is above, and the tank in the middle can be seen.
        const float distance = ImGui::GetFontSize();
        const float bottom = ImGui::GetMainViewport()->Size.y;
        ImGui::SetNextWindowPos(ImVec2(distance, bottom - distance), ImGuiCond_FirstUseEver, ImVec2(0.0f, 1.0f));

        if (ImGui::Begin("Gameplay", &m_isVisible, ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoCollapse))
        {
            DrawAimSettings(settings.aim);
            ImGui::Separator();
            ImGui::Checkbox("Gamepad Aim Assist", &settings.isAimAssistOn);
            ImGui::Checkbox("Always Show Border Tape", &settings.isTapeAlwaysVisible);
            ImGui::Checkbox("Camera Shake", &settings.isCameraShakeOn);
            ImGui::Separator();

            // The changes are saved by themselves, so there is only a way back. Gray if nothing is changed.
            const GameplaySettings defaults;
            ImGui::BeginDisabled(settings == defaults);
            if (ImGui::Button("Reset to Defaults"))
                settings = defaults;
            ImGui::EndDisabled();
        }
        ImGui::End();
    }
}
