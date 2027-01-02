#include "UI/LevelsMenu.h"

#include <imgui.h>

#include <format>
#include <utility>

namespace SmallCaliber::UI
{
    void LevelsMenu::Draw(const Gameplay::LevelCatalog& catalog, std::string_view currentLevel)
    {
        if (!ImGui::BeginMenu("Levels"))
            return;

        if (ImGui::MenuItem("Restart current level"))
            m_isRestartWanted = true;
        ImGui::Separator();

        for (const std::string& name : catalog.campaign)
            DrawLevel(catalog, name, currentLevel);
        if (!catalog.otherLevels.empty())
            ImGui::Separator();
        for (const std::string& name : catalog.otherLevels)
            DrawLevel(catalog, name, currentLevel);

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

    void LevelsMenu::DrawLevel(const Gameplay::LevelCatalog& catalog, const std::string& name, std::string_view currentLevel)
    {
        // What follows "##" is not shown: two levels may have the same title.
        const std::string label = std::format("{}##{}", Gameplay::GetTitleWithNumber(catalog, name), name);
        if (ImGui::MenuItem(label.c_str(), nullptr, name == currentLevel))
            m_choice = name;
    }
}
