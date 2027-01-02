#pragma once

#include "Gameplay/Level.h"
#include "Gameplay/LevelCatalog.h"

#include <expected>
#include <filesystem>
#include <functional>
#include <string>
#include <string_view>

namespace SmallCaliber::Editor
{
    // The folder for a new level: the English letters and the digits of its title, "ForestEdge" for "Forest edge". A title
    // without any becomes "Level", and a number comes to the end if there is such a folder already.
    [[nodiscard]] std::string FindFolderName(const std::filesystem::path& directory, std::string_view title);

    // An empty meadow on a summer day, with the tape around it and the player in the middle.
    [[nodiscard]] Gameplay::Level CreateNewLevel(std::string_view title);

    // Gives the level in the folder another title. The folder keeps its name, so nothing else has to change.
    [[nodiscard]] std::expected<void, std::string> ChangeTitle(const std::filesystem::path& directory, std::string_view name,
                                                               std::string title);

    // Takes the level out of the campaign and lets the function remove its folder. The last level of the campaign and the one
    // for measurements have to stay.
    [[nodiscard]] bool CanBeDeleted(const Gameplay::LevelCatalog& catalog, std::string_view name);
    [[nodiscard]] std::expected<void, std::string> DeleteLevel(
        const std::filesystem::path& directory, const Gameplay::LevelCatalog& catalog, std::string_view name,
        const std::function<std::expected<void, std::string>(const std::filesystem::path&)>& removeFolder);
}
