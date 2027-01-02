#include "UI/LightingWindow.h"

#include "UI/LightControls.h"
#include "UI/PropertyRows.h"
#include "UI/Windows.h"

#include <imgui.h>

namespace SmallCaliber::UI
{
    namespace
    {
        void DrawShadows(Renderer::LightingSettings& settings)
        {
            ImGui::SeparatorText("Shadows");
            ImGui::Checkbox("Sun shadows", &settings.areShadowsOn);
            ImGui::BeginDisabled(!settings.areShadowsOn);
            DrawSliderRow("Softness", settings.shadowSoftness, 0, Renderer::LightingSettings::MaxShadowSoftness, "%d%%");
            ImGui::EndDisabled();
        }

        void DrawOcclusion(Renderer::LightingSettings& settings)
        {
            using Renderer::LightingSettings;

            ImGui::SeparatorText("Ambient occlusion");
            ImGui::Checkbox("GTAO", &settings.isOcclusionOn);
            ImGui::BeginDisabled(!settings.isOcclusionOn);
            DrawSliderRow("Strength", settings.occlusionStrength, 0, LightingSettings::MaxOcclusionStrength, "%d%%");
            DrawSliderRow("Radius", settings.occlusionRadius, LightingSettings::MinOcclusionRadius,
                          LightingSettings::MaxOcclusionRadius, "%d cm");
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
        const float width = distance * 24.0f;
        ImGui::SetNextWindowSizeConstraints(ImVec2(width, 0.0f), ImVec2(width, viewport->WorkSize.y - distance));

        if (BeginWindow("Lighting", &m_isVisible, ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoCollapse))
        {
            DrawShadows(settings);
            DrawOcclusion(settings);
            DrawLightControls(light);
            ImGui::Separator();

            // The settings are saved by themselves, so there is only a way back. Gray if nothing is changed.
            const Renderer::LightingSettings defaults;
            ImGui::BeginDisabled(settings == defaults && light == levelLight);
            if (ImGui::Button("Reset to defaults"))
            {
                settings = defaults;
                light = levelLight;
            }
            ImGui::EndDisabled();
        }
        EndWindow();
    }
}
