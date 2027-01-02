#include "UI/GameplayWindow.h"

#include "UI/Windows.h"

#include <imgui.h>

namespace SmallCaliber::UI
{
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

        if (BeginWindow("Gameplay", &m_isVisible, ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoCollapse))
        {
            ImGui::SetNextItemWidth(ImGui::GetFontSize() * 11.0f);
            ImGui::SliderInt("Aim size", &settings.aimSize, GameplaySettings::MinAimSize, GameplaySettings::MaxAimSize, "%d%%",
                             ImGuiSliderFlags_AlwaysClamp);
            ImGui::Checkbox("Camera follows aim", &settings.isCameraFollowingAim);
            ImGui::Checkbox("Damage numbers", &settings.areDamageNumbersShown);
            ImGui::Checkbox("Enemy armor bars", &settings.areEnemyBarsShown);
            ImGui::Checkbox("Gamepad aim assist", &settings.isAimAssistOn);
            ImGui::Checkbox("Always show border tape", &settings.isTapeAlwaysVisible);
            ImGui::Checkbox("Camera shake", &settings.isCameraShakeOn);
            ImGui::Separator();

            // The changes are saved by themselves, so there is only a way back. Gray if nothing is changed.
            const GameplaySettings defaults;
            ImGui::BeginDisabled(settings == defaults);
            if (ImGui::Button("Reset to defaults"))
                settings = defaults;
            ImGui::EndDisabled();
        }
        EndWindow();
    }
}
