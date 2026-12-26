#include "UI/LightingWindow.h"

#include <imgui.h>

namespace SmallCaliber::UI
{
    void LightingWindow::Toggle() noexcept
    {
        m_isVisible = !m_isVisible;
    }

    bool LightingWindow::IsVisible() const noexcept
    {
        return m_isVisible;
    }

    void LightingWindow::Draw(Renderer::LightingSettings& settings)
    {
        if (!m_isVisible)
            return;

        // At first at the right edge, between the speed of the game and the window Post Effects.
        const float distance = ImGui::GetFontSize();
        const ImVec2 size = ImGui::GetMainViewport()->Size;
        ImGui::SetNextWindowPos(ImVec2(size.x - distance, size.y * 0.55f), ImGuiCond_FirstUseEver, ImVec2(1.0f, 0.5f));

        if (ImGui::Begin("Lighting", &m_isVisible, ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoCollapse))
        {
            ImGui::SeparatorText("Shadows");
            ImGui::Checkbox("Sun Shadows", &settings.areShadowsOn);
            ImGui::BeginDisabled(!settings.areShadowsOn);
            ImGui::SetNextItemWidth(ImGui::GetFontSize() * 11.0f);
            ImGui::SliderInt("Softness", &settings.shadowSoftness, 0, Renderer::LightingSettings::MaxShadowSoftness, "%d%%",
                             ImGuiSliderFlags_AlwaysClamp);
            ImGui::EndDisabled();
            ImGui::Separator();

            // The changes are saved by themselves, so there is only a way back. Gray if nothing is changed.
            const Renderer::LightingSettings defaults;
            ImGui::BeginDisabled(settings == defaults);
            if (ImGui::Button("Reset to Defaults"))
                settings = defaults;
            ImGui::EndDisabled();
        }
        ImGui::End();
    }
}
