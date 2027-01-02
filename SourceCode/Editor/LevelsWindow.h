#pragma once

#include "Gameplay/LevelCatalog.h"

#include <array>
#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace SmallCaliber::Editor
{
    // The list of all levels: loads and renames them, orders the campaign, makes new levels. It only says what the designer
    // wants.
    class LevelsWindow
    {
    public:
        struct Request
        {
            enum class Kind
            {
                Load,
                Create,
                Rename,
                Delete,
                ChangeCampaign,
            };

            Kind kind = Kind::Load;
            std::string name;                  // Of the folder of the level, empty for a new one
            std::string title;                 // The new one
            std::vector<std::string> campaign; // Only for ChangeCampaign
        };

        // Shows the window if it is hidden and hides it if it is shown.
        void Toggle() noexcept;
        [[nodiscard]] bool IsVisible() const noexcept;

        [[nodiscard]] std::optional<Request> Draw(const Gameplay::LevelCatalog& catalog, const std::string& currentLevel);

    private:
        // The small window that asks for a title.
        enum class Dialog
        {
            None,
            Create,
            Rename,
        };

        void DrawLevel(const Gameplay::LevelCatalog& catalog, const std::string& name, const std::string& currentLevel);
        void DrawButtons(const Gameplay::LevelCatalog& catalog, const std::string& currentLevel,
                         std::optional<Request>& request);
        void OpenDialog(Dialog dialog, std::string_view title);
        void DrawDialog(std::optional<Request>& request);

        static constexpr std::size_t MaxTitleLength = 64; // In bytes

        bool m_isVisible = false;
        std::string m_chosenLevel; // A click on a level only chooses it
        Dialog m_dialog = Dialog::None;
        std::array<char, MaxTitleLength> m_title{}; // Dear ImGui writes into it, with a zero at the end
    };
}
