#pragma once

#include <expected>
#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

namespace SmallCaliber::Gameplay
{
    // Which levels there are. A level is called by the name of its folder in Assets/Levels.
    struct LevelCatalog
    {
        std::vector<std::string> campaign;    // In the order in which they are played, at least one
        std::vector<std::string> otherLevels; // For trying things out, by the alphabet
    };

    // The names in Campaign.json. Returns a message if the text makes no sense.
    [[nodiscard]] std::expected<std::vector<std::string>, std::string> ParseCampaign(std::string_view JSONText);

    // Looks through the folder with all levels. A level of the campaign that is not there is a mistake.
    [[nodiscard]] std::expected<LevelCatalog, std::string> LoadLevelCatalog(const std::filesystem::path& directory);

    [[nodiscard]] std::filesystem::path GetLevelPath(const std::filesystem::path& directory, std::string_view name);
}
