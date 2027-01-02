#include "UI/LightControls.h"

#include "UI/PropertyRows.h"

#include <imgui.h>

namespace SmallCaliber::UI
{
    namespace
    {
        // The colors are written into the light at once, so nobody has to know if they were changed.
        void DrawColor(const char* name, glm::vec3& color)
        {
            static_cast<void>(DrawColorRow(name, color));
        }

        void DrawSun(Renderer::SunLight& sun)
        {
            constexpr float MaxBrightness = 10.0f;

            // Both sections have a slider with the same name.
            ImGui::PushID("Sun");
            ImGui::SeparatorText("Sun / moon");
            DrawSliderRow("Height", sun.heightInDegrees, Renderer::SunLight::MinHeightInDegrees,
                          Renderer::SunLight::MaxHeightInDegrees, "%.0f deg");
            DrawSliderRow("Direction", sun.headingInDegrees, 0.0f, 360.0f, "%.0f deg");
            DrawSliderRow("Brightness", sun.brightness, 0.0f, MaxBrightness, "%.2f");
            DrawColor("Color", sun.color);
            ImGui::PopID();
        }

        void DrawSky(Renderer::SkyLight& sky, Renderer::CloudLight& clouds)
        {
            constexpr float MaxBrightness = 3.0f;

            ImGui::PushID("Sky");
            ImGui::SeparatorText("Sky");
            DrawSliderRow("Brightness", sky.brightness, 0.0f, MaxBrightness, "%.2f");
            DrawColor("Above", sky.zenithColor);
            DrawColor("Horizon", sky.horizonColor);
            DrawColor("From the ground", sky.groundColor);
            DrawSliderRow("Cloud shadows", clouds.shadowStrength, 0, 100, "%d%%");
            ImGui::PopID();
        }
    }

    void DrawLightControls(Renderer::SceneLight& light)
    {
        DrawSun(light.sun);
        DrawSky(light.sky, light.clouds);
    }
}
