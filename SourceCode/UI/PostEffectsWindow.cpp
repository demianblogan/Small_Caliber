#include "UI/PostEffectsWindow.h"

#include <imgui.h>

#include <cstddef>

namespace SmallCaliber::UI
{
    namespace
    {
        // All names are seen at once, so two curves can be compared with one click.
        void DrawToneCurves(Renderer::ToneCurve& chosen)
        {
            ImGui::SeparatorText("Tone Curve");
            for (std::size_t index = 0; index < Renderer::ToneCurveNames.size(); ++index)
            {
                const auto curve = static_cast<Renderer::ToneCurve>(index);
                // data() ends with a zero here, because the names are string literals.
                if (ImGui::RadioButton(Renderer::ToneCurveNames[index].data(), chosen == curve))
                    chosen = curve;
            }
        }
    }

    void PostEffectsWindow::Toggle() noexcept
    {
        m_isVisible = !m_isVisible;
    }

    bool PostEffectsWindow::IsVisible() const noexcept
    {
        return m_isVisible;
    }

    void PostEffectsWindow::Draw(Renderer::PostEffectSettings& settings)
    {
        if (!m_isVisible)
            return;

        // At first in the lower right corner, which the other windows leave free.
        const float distance = ImGui::GetFontSize();
        const ImVec2 size = ImGui::GetMainViewport()->Size;
        ImGui::SetNextWindowPos(ImVec2(size.x - distance, size.y - distance), ImGuiCond_FirstUseEver, ImVec2(1.0f, 1.0f));

        if (ImGui::Begin("Post Effects", &m_isVisible, ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoCollapse))
        {
            DrawToneCurves(settings.toneCurve);
            ImGui::SeparatorText("Motion");
            ImGui::Checkbox("Show Motion", &settings.isMotionShown);
            ImGui::Separator();

            // The changes are saved by themselves, so there is only a way back. Gray if nothing is changed.
            const Renderer::PostEffectSettings defaults;
            ImGui::BeginDisabled(settings == defaults);
            if (ImGui::Button("Reset to Defaults"))
                settings = defaults;
            ImGui::EndDisabled();
        }
        ImGui::End();
    }
}
