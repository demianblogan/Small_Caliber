#pragma once

#include <filesystem>

namespace SmallCaliber::Platform
{
    // The folder for the files of the player: settings and later saves. It is in AppData, because the folder of the game
    // may be read-only. Empty if Windows does not tell it.
    [[nodiscard]] std::filesystem::path GetUserDirectory();
}
