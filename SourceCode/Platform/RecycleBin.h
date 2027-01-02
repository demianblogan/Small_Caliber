#pragma once

#include <expected>
#include <filesystem>
#include <string>

namespace SmallCaliber::Platform
{
    // Puts a file or a folder with everything in it into the recycle bin of Windows, where the user can take it out again. The
    // path must be absolute. Returns a message if it has not worked.
    [[nodiscard]] std::expected<void, std::string> MoveToRecycleBin(const std::filesystem::path& path);
}
