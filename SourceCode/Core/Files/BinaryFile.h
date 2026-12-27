#pragma once

#include <cstddef>
#include <expected>
#include <filesystem>
#include <span>
#include <string>
#include <vector>

namespace SmallCaliber::Core
{
    // Reads the whole file as it is. Returns a message with the path if that is not possible.
    [[nodiscard]] std::expected<std::vector<std::byte>, std::string> ReadBinaryFile(const std::filesystem::path& path);

    // Replaces the file or creates it, also its folder. If the game or the computer stops in the middle, the old file
    // stays whole. Returns a message with the path if that is not possible.
    [[nodiscard]] std::expected<void, std::string> WriteBinaryFile(const std::filesystem::path& path,
                                                                   std::span<const std::byte> bytes);
}
