#pragma once

#include "Gameplay/LevelCatalog.h"

#include <optional>
#include <string>
#include <string_view>

namespace SmallCaliber::UI
{
    // The menu of the developer console that starts another level.
    class LevelsMenu
    {
    public:
        // Called inside of a menu bar.
        void Draw(const Gameplay::LevelCatalog& catalog, std::string_view currentLevel);

        // The level that was chosen since the last call, if there is one.
        [[nodiscard]] std::optional<std::string> TakeChoice() noexcept;

    private:
        void DrawLevel(const std::string& label, const std::string& name, std::string_view currentLevel);

        std::optional<std::string> m_choice;
    };
}
