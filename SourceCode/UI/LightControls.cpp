#include "UI/LightControls.h"

#include <glm/gtc/color_space.hpp>
#include <glm/gtc/type_ptr.hpp>
#include <glm/vec3.hpp>
#include <imgui.h>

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

    void DrawLightControls(Renderer::SceneLight& light)
    {
        DrawSun(light.sun);
        DrawSky(light.sky);
        DrawClouds(light.clouds);
    }
}
