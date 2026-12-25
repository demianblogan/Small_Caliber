#include "UI/DebugOverlay.h"

#include "Core/BuildConfiguration.h"
#include "Core/Version.h"

#include <imgui.h>

#include <format>
#include <string>

namespace SmallCaliber::UI
{
    namespace
    {
        void DrawLine(const std::string& text)
        {
            ImGui::TextUnformatted(text.data(), text.data() + text.size());
        }
    }

    void DebugOverlay::Toggle() noexcept
    {
        m_isVisible = !m_isVisible;
    }

    void DebugOverlay::Draw(const DebugInformation& information) const
    {
        if (!m_isVisible)
            return;

        // Only the first time: after that it stays where it was moved to.
        const float margin = ImGui::GetFontSize();
        ImGui::SetNextWindowPos(ImVec2(margin, margin), ImGuiCond_FirstUseEver);

        // End() is needed even if Begin() says that the window is collapsed.
        if (ImGui::Begin("Debug (F1)", nullptr, ImGuiWindowFlags_AlwaysAutoResize))
        {
            DrawLine(
                std::format("Small Caliber {} ({})", Core::GetGameVersionString(), Core::IsDebugBuild ? "Debug" : "Release"));
            DrawLine(std::format("Picture: {} x {}", information.windowSize.width, information.windowSize.height));

            ImGui::SeparatorText("Input");
            const Input::TankControls& controls = information.tankControls;
            DrawLine(std::format("Move: {:5.2f}, {:5.2f}", controls.moveDirection.x, controls.moveDirection.y));
            DrawLine(std::format("Aim:  {:5.0f}, {:5.0f}", controls.aimPosition.x, controls.aimPosition.y));
            DrawLine(std::format("Fire: {}", controls.isFiring ? "yes" : "no"));
        }
        ImGui::End();
    }
}
