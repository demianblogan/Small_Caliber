#pragma once

#include <expected>
#include <filesystem>
#include <functional>
#include <map>
#include <string>
#include <string_view>

namespace SmallCaliber::Gameplay
{
    // What the player reads in a level, in the language of the game. A level knows only the names of its texts, such as
    // "DestroyScouts".
    using LevelTexts = std::map<std::string, std::string, std::less<>>;

    // Every text has its languages side by side. English is needed, and the game shows no other one yet.
    [[nodiscard]] std::expected<LevelTexts, std::string> ParseLevelTexts(std::string_view JSONText);

    // Texts.json beside Level.json.
    [[nodiscard]] std::filesystem::path GetLevelTextsPath(const std::filesystem::path& levelPath);

    // Empty if there is no such file. Only people write it, and never the editor. The message contains the path.
    [[nodiscard]] std::expected<LevelTexts, std::string> LoadLevelTexts(const std::filesystem::path& path);
}
