#pragma once

#include "Gameplay/Level.h"

#include <cstddef>
#include <expected>
#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

namespace SmallCaliber::Editor
{
    // Says why there cannot be a new level with this name: it becomes the name of a folder, and nothing may be there yet.
    [[nodiscard]] std::expected<void, std::string> CheckNewLevelName(const std::filesystem::path& directory,
                                                                     std::string_view name);

    // An empty meadow on a summer day, with the tape around it and the player in the middle.
    [[nodiscard]] Gameplay::Level CreateNewLevel(std::string_view name);

    // Renames the folder of the level, and its name in the campaign if it is there. After a mistake everything is as before.
    [[nodiscard]] std::expected<void, std::string> RenameLevel(const std::filesystem::path& directory,
                                                               const std::vector<std::string>& campaign, std::string_view name,
                                                               std::string_view newName);
}
