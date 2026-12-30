#include "UI/LightingWindow.h"

#include "UI/LightControls.h"

#include <imgui.h>

#include <limits>

namespace SmallCaliber::UI
{
    namespace
    {
        void DrawShadows(Renderer::LightingSettings& settings)
        {
            ImGui::SeparatorText("Shadows");
            ImGui::Checkbox("Sun Shadows", &settings.areShadowsOn);
            ImGui::BeginDisabled(!settings.areShadowsOn);
            ImGui::SetNextItemWidth(ImGui::GetFontSize() * 11.0f);
            ImGui::SliderInt("Softness", &settings.shadowSoftness, 0, Renderer::LightingSettings::MaxShadowSoftness, "%d%%",
                             ImGuiSliderFlags_AlwaysClamp);
            ImGui::EndDisabled();
        }

        void DrawOcclusion(Renderer::LightingSettings& settings)
        {
            using Renderer::LightingSettings;

            ImGui::SeparatorText("Ambient Occlusion");
            ImGui::Checkbox("GTAO", &settings.isOcclusionOn);
            ImGui::BeginDisabled(!settings.isOcclusionOn);
            ImGui::SetNextItemWidth(ImGui::GetFontSize() * 11.0f);
            ImGui::SliderInt("Strength", &settings.occlusionStrength, 0, LightingSettings::MaxOcclusionStrength, "%d%%",
                             ImGuiSliderFlags_AlwaysClamp);
            ImGui::SetNextItemWidth(ImGui::GetFontSize() * 11.0f);
            ImGui::SliderInt("Radius", &settings.occlusionRadius, LightingSettings::MinOcclusionRadius,
                             LightingSettings::MaxOcclusionRadius, "%d cm", ImGuiSliderFlags_AlwaysClamp);
            ImGui::EndDisabled();
        }
    }

    void LightingWindow::Toggle() noexcept
    {
        m_isVisible = !m_isVisible;
    }

    bool LightingWindow::IsVisible() const noexcept
    {
        return m_isVisible;
    }

    void LightingWindow::Draw(Renderer::LightingSettings& settings, Renderer::SceneLight& light,
                              const Renderer::SceneLight& levelLight)
    {
        if (!m_isVisible)
            return;

        // At first at the left edge: at the right one it would hide the speed of the game.
        const float distance = ImGui::GetFontSize();
        const ImGuiViewport* viewport = ImGui::GetMainViewport();
        ImGui::SetNextWindowPos(ImVec2(distance, viewport->WorkPos.y + distance * 0.5f), ImGuiCond_FirstUseEver);

        // The window is long. Where it does not fit into the picture, it can be scrolled.
        constexpr float NoLimit = std::numeric_limits<float>::max();
        ImGui::SetNextWindowSizeConstraints(ImVec2(0.0f, 0.0f), ImVec2(NoLimit, viewport->WorkSize.y - distance));

        if (ImGui::Begin("Lighting", &m_isVisible, ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoCollapse))
        {
            DrawShadows(settings);
            DrawOcclusion(settings);

            ImGui::Spacing();
            ImGui::TextDisabled("The light of the level, not saved");
            DrawLightControls(light);
            ImGui::Separator();

            // The settings are saved by themselves, so there is only a way back. Gray if nothing is changed.
            const Renderer::LightingSettings defaults;
            ImGui::BeginDisabled(settings == defaults && light == levelLight);
            if (ImGui::Button("Reset to Defaults"))
            {
                settings = defaults;
                light = levelLight;
            }
            ImGui::EndDisabled();
        }
        ImGui::End();
    }
}
