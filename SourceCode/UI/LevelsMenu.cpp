#include "UI/LevelsMenu.h"

#include <imgui.h>

#include <format>
#include <utility>

namespace SmallCaliber::UI
{
    namespace
    {
        // Such as "1:12, 2 of 3 stars". Empty for a level that was never won.
        std::string DescribeBestResult(const Gameplay::BestResults& bestResults, const std::string& level)
        {
            const auto best = bestResults.find(level);
            if (best == bestResults.end())
                return {};

            const Gameplay::LevelStars& stars = best->second.stars;
            const int count = (stars.isFast ? 1 : 0) + (stars.isUntouched ? 1 : 0) + (stars.isAdditionalDone ? 1 : 0);

            return std::format("{}:{:02}, {} of 3 stars", best->second.seconds / 60, best->second.seconds % 60, count);
        }
    }

    void LevelsMenu::Draw(const Gameplay::LevelCatalog& catalog, const Gameplay::BestResults& bestResults,
                          std::string_view currentLevel)
    {
        if (!ImGui::BeginMenu("Levels"))
            return;

        if (ImGui::MenuItem("Restart current level"))
            m_isRestartWanted = true;
        ImGui::Separator();

        for (const std::string& name : catalog.campaign)
            DrawLevel(catalog, bestResults, name, currentLevel);
        if (!catalog.otherLevels.empty())
            ImGui::Separator();
        for (const std::string& name : catalog.otherLevels)
            DrawLevel(catalog, bestResults, name, currentLevel);

        // A menu of its own, so that one wrong click does not do it.
        ImGui::Separator();
        if (ImGui::BeginMenu("Reset best results", !bestResults.empty()))
        {
            m_isResultResetWanted |= ImGui::MenuItem("Reset them for all levels");
            ImGui::EndMenu();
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

    bool LevelsMenu::TakeResultReset() noexcept
    {
        return std::exchange(m_isResultResetWanted, false);
    }

    void LevelsMenu::DrawLevel(const Gameplay::LevelCatalog& catalog, const Gameplay::BestResults& bestResults,
                               const std::string& name, std::string_view currentLevel)
    {
        // What follows "##" is not shown: two levels may have the same title.
        const std::string label = std::format("{}##{}", Gameplay::GetTitleWithNumber(catalog, name), name);
        if (ImGui::MenuItem(label.c_str(), DescribeBestResult(bestResults, name).c_str(), name == currentLevel))
            m_choice = name;
    }
}
