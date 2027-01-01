#include "UI/LevelsMenu.h"

#include <imgui.h>

#include <cstddef>
#include <format>
#include <utility>

namespace SmallCaliber::UI
{
    void LevelsMenu::Draw(const Gameplay::LevelCatalog& catalog, std::string_view currentLevel)
    {
        if (!ImGui::BeginMenu("Levels"))
            return;

        if (ImGui::MenuItem("Restart Current Level"))
            m_isRestartWanted = true;
        // Reads the file again, so a change in it is seen at once.
        if (ImGui::MenuItem("Reload"))
            m_choice = std::string(currentLevel);
        ImGui::Separator();

        for (std::size_t index = 0; index < catalog.campaign.size(); ++index)
            DrawLevel(std::format("{}. {}", index + 1, catalog.campaign[index]), catalog.campaign[index], currentLevel);

        if (!catalog.otherLevels.empty())
        {
            ImGui::Separator();
            for (const std::string& name : catalog.otherLevels)
                DrawLevel(name, name, currentLevel);
        }

        ImGui::EndMenu();
    }

    std::optional<std::string> LevelsMenu::TakeChoice() noexcept
    {
        return std::exchange(m_choice, std::nullopt);
    }

    bool LevelsMenu::TakeRestart() noexcept
    {
        return std::exchange(m_isRestartWanted, false);
    }

    void LevelsMenu::DrawLevel(const std::string& label, const std::string& name, std::string_view currentLevel)
    {
        if (ImGui::MenuItem(label.c_str(), nullptr, name == currentLevel))
            m_choice = name;
    }
}
