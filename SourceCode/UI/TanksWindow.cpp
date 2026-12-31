#include "UI/TanksWindow.h"

#include <imgui.h>

#include <array>
#include <cstddef>

namespace SmallCaliber::UI
{
    namespace
    {
        struct Slider
        {
            const char* name = nullptr;
            const char* format = nullptr;
            const char* newSection = nullptr; // The title above the slider if a section starts with it
        };

        // In the order of Gameplay::HandlingProperties.
        constexpr std::array Sliders{
            Slider{.name = "Max Speed", .format = "%.1f m/s"},
            Slider{.name = "Reverse Speed", .format = "%.1f m/s"},
            Slider{.name = "Acceleration", .format = "%.1f m/s\u00B2"},
            Slider{.name = "Braking", .format = "%.1f m/s\u00B2"},
            Slider{.name = "Hull Turning", .format = "%.0f\u00B0/s"},
            Slider{.name = "Turret Turning", .format = "%.0f\u00B0/s"},
            Slider{.name = "Reloading", .format = "%.2f s", .newSection = "Gun"},
            Slider{.name = "Shell Speed", .format = "%.0f m/s"},
            Slider{.name = "Range", .format = "%.0f m"},
            Slider{.name = "Start and Braking", .format = "%.0f%%", .newSection = "Swaying Hull"},
            Slider{.name = "Turns", .format = "%.0f%%"},
            Slider{.name = "Swings per Second", .format = "%.1f"},
            Slider{.name = "Damping", .format = "%.0f%%"},
        };
        static_assert(Sliders.size() == Gameplay::HandlingProperties.size());

        void DrawSliders(Gameplay::TankHandling& handling)
        {
            ImGui::PushItemWidth(ImGui::GetFontSize() * 16.0f);
            for (std::size_t index = 0; index < Sliders.size(); ++index)
            {
                const Gameplay::HandlingProperty& property = Gameplay::HandlingProperties[index];
                if (Sliders[index].newSection != nullptr)
                    ImGui::SeparatorText(Sliders[index].newSection);

                float value = handling.*property.value / property.unit;
                // A number typed after Ctrl+click stays in the range, too.
                if (ImGui::SliderFloat(Sliders[index].name, &value, property.min, property.max, Sliders[index].format,
                                       ImGuiSliderFlags_AlwaysClamp))
                    handling.*property.value = value * property.unit;
            }
            ImGui::PopItemWidth();
        }

        void DrawTab(const char* name, Gameplay::TankHandling& handling)
        {
            if (!ImGui::BeginTabItem(name))
                return;

            DrawSliders(handling);
            ImGui::EndTabItem();
        }
    }

    void TanksWindow::Toggle() noexcept
    {
        m_isVisible = !m_isVisible;
    }

    bool TanksWindow::IsVisible() const noexcept
    {
        return m_isVisible;
    }

    void TanksWindow::Draw(Gameplay::TankBalance& balance, Gameplay::TankBalanceFile& file)
    {
        if (!m_isVisible)
            return;

        // At first below the bar of the console.
        const float fontSize = ImGui::GetFontSize();
        ImGui::SetNextWindowPos(ImVec2(fontSize, fontSize * 3.0f), ImGuiCond_FirstUseEver);

        if (ImGui::Begin("Tanks", &m_isVisible, ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoCollapse))
        {
            if (ImGui::BeginTabBar("Kinds"))
            {
                DrawTab("Player", balance.player);
                for (std::size_t kind = 0; kind < Gameplay::EnemyNames.size(); ++kind)
                    DrawTab(Gameplay::EnemyNames[kind].data(), balance.enemies[kind]);
                ImGui::EndTabBar();
            }
            ImGui::Separator();

            // Gray while there is nothing to save.
            ImGui::BeginDisabled(balance == file.GetSaved());
            if (ImGui::Button("Save"))
                m_saveError = file.Save(balance).error_or("");
            ImGui::SameLine();
            if (ImGui::Button("Reset"))
                balance = file.GetSaved();
            ImGui::EndDisabled();

            if (!m_saveError.empty())
                ImGui::TextWrapped("Not saved: %s", m_saveError.c_str());
        }
        ImGui::End();
    }
}
