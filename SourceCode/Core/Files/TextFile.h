#pragma once

#include <expected>
#include <filesystem>
#include <string>
#include <string_view>

namespace SmallCaliber::Core
{
    // Both return a message with the path if they fail.

    [[nodiscard]] std::expected<std::string, std::string> ReadTextFile(const std::filesystem::path& path);

    // Replaces the file or creates it, also its folder. If the game or the computer stops in the middle, the old file
    // stays whole.
    [[nodiscard]] std::expected<void, std::string> WriteTextFile(const std::filesystem::path& path, std::string_view text);
}
