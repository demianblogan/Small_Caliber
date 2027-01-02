#pragma once

#include <expected>
#include <filesystem>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace SmallCaliber::Gameplay
{
    // The level for measurements and for trying things out. It must keep its name.
    inline constexpr std::string_view TestLevelName = "TestGround";

    // Which levels there are. A level is called by the name of its folder in Assets/Levels.
    struct LevelCatalog
    {
        std::vector<std::string> campaign;    // In the order in which they are played, at least one
        std::vector<std::string> otherLevels; // For trying things out, by the alphabet

        // What the player reads, by the names of the levels.
        std::map<std::string, std::string, std::less<>> titles;
    };

    // Such as "Level 1. Tanker Initiation". A level outside of the campaign has no number.
    [[nodiscard]] std::string GetTitleWithNumber(const LevelCatalog& catalog, std::string_view name);

    // The level of the campaign after this one. Empty after the last one and for a level outside of the campaign.
    [[nodiscard]] std::optional<std::string> FindNextLevel(const LevelCatalog& catalog, std::string_view name);

    // The names in Campaign.json. Returns a message if the text makes no sense.
    [[nodiscard]] std::expected<std::vector<std::string>, std::string> ParseCampaign(std::string_view JSONText);

    // Looks through the folder with all levels. A level of the campaign that is not there is a mistake.
    [[nodiscard]] std::expected<LevelCatalog, std::string> LoadLevelCatalog(const std::filesystem::path& directory);

    // Writes Campaign.json. There must be at least one level.
    [[nodiscard]] std::expected<void, std::string> SaveCampaign(const std::filesystem::path& directory,
                                                                const std::vector<std::string>& campaign);

    [[nodiscard]] std::filesystem::path GetLevelPath(const std::filesystem::path& directory, std::string_view name);
}
