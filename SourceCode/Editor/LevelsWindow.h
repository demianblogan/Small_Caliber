#pragma once

#include "Gameplay/LevelCatalog.h"

#include <array>
#include <cstddef>
#include <optional>
#include <string>
#include <vector>

namespace SmallCaliber::Editor
{
    // The list of all levels: opens them, orders the campaign, makes new levels. It only says what the designer wants.
    class LevelsWindow
    {
    public:
        struct Request
        {
            enum class Kind
            {
                Open,
                Create,
                Copy,   // The level that is open now, as it is shown
                Rename, // Also the level that is open now
                ChangeCampaign,
            };

            Kind kind = Kind::Open;
            std::string name;                  // Of the level to open, or the new name
            std::vector<std::string> campaign; // Only for ChangeCampaign
        };

        // Shows the window if it is hidden and hides it if it is shown.
        void Toggle() noexcept;
        [[nodiscard]] bool IsVisible() const noexcept;

        [[nodiscard]] std::optional<Request> Draw(const Gameplay::LevelCatalog& catalog, const std::string& currentLevel);

    private:
        static constexpr std::size_t MaxNameLength = 40;

        bool m_isVisible = false;
        std::array<char, MaxNameLength + 1> m_newName{}; // Dear ImGui writes into it, with a zero at the end
    };
}
