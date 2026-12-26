#include "UI/LightingWindow.h"

#include <glm/gtc/color_space.hpp>
#include <glm/gtc/type_ptr.hpp>
#include <glm/vec3.hpp>
#include <imgui.h>

#include <limits>

namespace SmallCaliber::UI
{
    namespace
    {
        void DrawSlider(const char* name, float& value, float min, float max, const char* format)
        {
            ImGui::SetNextItemWidth(ImGui::GetFontSize() * 11.0f);
            ImGui::SliderFloat(name, &value, min, max, format, ImGuiSliderFlags_AlwaysClamp);
        }

        // A field with the color; a click on it opens a window where another one can be chosen.
        void DrawColor(const char* name, glm::vec3& color)
        {
            // The window shows colors as they are on the screen, but light is counted in linear numbers.
            glm::vec3 screenColor = glm::convertLinearToSRGB(color);
            if (ImGui::ColorEdit3(name, glm::value_ptr(screenColor), ImGuiColorEditFlags_NoInputs))
                color = glm::convertSRGBToLinear(screenColor);
        }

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

        void DrawSun(Renderer::SunLight& sun)
        {
            constexpr float MaxBrightness = 10.0f;

            // Both sections have a slider with the same name.
            ImGui::PushID("Sun");
            ImGui::SeparatorText("Sun / Moon");
            DrawSlider("Height", sun.heightInDegrees, Renderer::SunLight::MinHeightInDegrees,
                       Renderer::SunLight::MaxHeightInDegrees, "%.0f deg");
            DrawSlider("Direction", sun.headingInDegrees, 0.0f, 360.0f, "%.0f deg");
            DrawSlider("Brightness", sun.brightness, 0.0f, MaxBrightness, "%.2f");
            DrawColor("Color", sun.color);
            ImGui::PopID();
        }

        void DrawSky(Renderer::SkyLight& sky)
        {
            constexpr float MaxBrightness = 3.0f;

            ImGui::PushID("Sky");
            ImGui::SeparatorText("Sky");
            DrawSlider("Brightness", sky.brightness, 0.0f, MaxBrightness, "%.2f");
            DrawColor("Above", sky.zenithColor);
            DrawColor("Horizon", sky.horizonColor);
            DrawColor("From the Ground", sky.groundColor);
            ImGui::PopID();
        }

        void DrawClouds(Renderer::CloudLight& clouds)
        {
            ImGui::SeparatorText("Clouds");
            ImGui::SetNextItemWidth(ImGui::GetFontSize() * 11.0f);
            ImGui::SliderInt("Shadows", &clouds.shadowStrength, 0, 100, "%d%%", ImGuiSliderFlags_AlwaysClamp);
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
            DrawSun(light.sun);
            DrawSky(light.sky);
            DrawClouds(light.clouds);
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
