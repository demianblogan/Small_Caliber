#include "UI/UnitsWindow.h"

#include "UI/Windows.h"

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
        constexpr std::array HandlingSliders{
            Slider{.name = "Max speed", .format = "%.1f m/s"},
            Slider{.name = "Reverse speed", .format = "%.1f m/s"},
            Slider{.name = "Acceleration", .format = "%.1f m/s\u00B2"},
            Slider{.name = "Braking", .format = "%.1f m/s\u00B2"},
            Slider{.name = "Hull turning", .format = "%.0f\u00B0/s"},
            Slider{.name = "Turret turning", .format = "%.0f\u00B0/s"},
            Slider{.name = "Reloading", .format = "%.2f s", .newSection = "Gun"},
            Slider{.name = "Shell speed", .format = "%.0f m/s"},
            Slider{.name = "Range", .format = "%.0f m"},
            Slider{.name = "Start and braking", .format = "%.0f%%", .newSection = "Swaying hull"},
            Slider{.name = "Turns", .format = "%.0f%%"},
            Slider{.name = "Swings per second", .format = "%.1f"},
            Slider{.name = "Damping", .format = "%.0f%%"},
        };
        static_assert(HandlingSliders.size() == Gameplay::HandlingProperties.size());

        // In the order of Gameplay::EnemyRangeProperties.
        constexpr std::array RangeSliders{
            Slider{.name = "Sight", .format = "%.0f m", .newSection = "Senses"},
            Slider{.name = "Angle of sight", .format = "%.0f\u00B0"},
            Slider{.name = "Hears an engine", .format = "%.0f m"},
            Slider{.name = "Hears shots and shells", .format = "%.0f m"},
            Slider{.name = "Post", .format = "%.0f m", .newSection = "Leaving the post"},
            Slider{.name = "Pursuit", .format = "%.0f m"},
        };
        static_assert(RangeSliders.size() == Gameplay::EnemyRangeProperties.size());

        template <typename Numbers, std::size_t Count>
        void DrawSliders(const std::array<Slider, Count>& sliders,
                         const std::array<Gameplay::NumberProperty<Numbers>, Count>& properties, Numbers& numbers)
        {
            ImGui::PushItemWidth(ImGui::GetFontSize() * 16.0f);
            for (std::size_t index = 0; index < Count; ++index)
            {
                const Gameplay::NumberProperty<Numbers>& property = properties[index];
                if (sliders[index].newSection != nullptr)
                    ImGui::SeparatorText(sliders[index].newSection);

                float value = numbers.*property.value / property.unit;
                // A number typed after Ctrl+click stays in the range, too.
                if (ImGui::SliderFloat(sliders[index].name, &value, property.min, property.max, sliders[index].format,
                                       ImGuiSliderFlags_AlwaysClamp))
                    numbers.*property.value = value * property.unit;
            }
            ImGui::PopItemWidth();
        }

        // The player has no ranges.
        void DrawTab(const char* name, Gameplay::TankHandling& handling, Gameplay::EnemyRanges* ranges)
        {
            if (!ImGui::BeginTabItem(name))
                return;

            DrawSliders(HandlingSliders, Gameplay::HandlingProperties, handling);
            if (ranges != nullptr)
                DrawSliders(RangeSliders, Gameplay::EnemyRangeProperties, *ranges);
            ImGui::EndTabItem();
        }
    }

    void UnitsWindow::Toggle() noexcept
    {
        m_isVisible = !m_isVisible;
    }

    bool UnitsWindow::IsVisible() const noexcept
    {
        return m_isVisible;
    }

    void UnitsWindow::Draw(Gameplay::TankBalance& balance, Gameplay::TankBalanceFile& file)
    {
        if (!m_isVisible)
            return;

        // At first below the bar of the console.
        const float fontSize = ImGui::GetFontSize();
        ImGui::SetNextWindowPos(ImVec2(fontSize, fontSize * 3.0f), ImGuiCond_FirstUseEver);

        if (BeginWindow("Units", &m_isVisible, ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoCollapse))
        {
            if (ImGui::BeginTabBar("Kinds"))
            {
                DrawTab("Player", balance.player, nullptr);
                for (std::size_t kind = 0; kind < Gameplay::EnemyNames.size(); ++kind)
                    DrawTab(Gameplay::EnemyNames[kind].data(), balance.enemies[kind], &balance.enemyRanges[kind]);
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
        EndWindow();
    }
}
