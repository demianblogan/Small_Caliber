#pragma once

#include <filesystem>

namespace SmallCaliber::Core
{
    // The root of the repository, if the given folder is somewhere inside of it: then the game was built here and not
    // unpacked from an archive. Otherwise empty.
    [[nodiscard]] std::filesystem::path FindProjectDirectory(const std::filesystem::path& start);
}
