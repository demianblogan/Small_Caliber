#pragma once

#include <cstddef>
#include <expected>
#include <filesystem>
#include <string>
#include <vector>

namespace SmallCaliber::Core
{
    // Reads the whole file as it is. Returns a message with the path if that is not possible.
    [[nodiscard]] std::expected<std::vector<std::byte>, std::string> ReadBinaryFile(const std::filesystem::path& path);
}
