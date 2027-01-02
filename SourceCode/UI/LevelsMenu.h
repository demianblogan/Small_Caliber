#pragma once

#include "Gameplay/BestResults.h"
#include "Gameplay/LevelCatalog.h"

#include <optional>
#include <string>
#include <string_view>

namespace SmallCaliber::UI
{
    // The menu of the developer console that starts another level and shows the best results.
    class LevelsMenu
    {
    public:
        // Called inside of a menu bar.
        void Draw(const Gameplay::LevelCatalog& catalog, const Gameplay::BestResults& bestResults,
                  std::string_view currentLevel);

        // The level that was chosen since the last call, if there is one. It may be the current one: its file is read again
        // then, so a change in it is seen.
        [[nodiscard]] std::optional<std::string> TakeChoice() noexcept;

        // True once after the player wants to begin the current level again, without reading its file.
        [[nodiscard]] bool TakeRestart() noexcept;

        // True once after the best results of all levels were to be forgotten.
        [[nodiscard]] bool TakeResultReset() noexcept;

    private:
        void DrawLevel(const Gameplay::LevelCatalog& catalog, const Gameplay::BestResults& bestResults,
                       const std::string& name, std::string_view currentLevel);

        std::optional<std::string> m_choice;
        bool m_isRestartWanted = false;
        bool m_isResultResetWanted = false;
    };
}
