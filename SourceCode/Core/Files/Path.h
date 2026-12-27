#pragma once

#include <filesystem>
#include <string>
#include <string_view>

namespace SmallCaliber::Core
{
    // For messages. path.string() uses the code page of Windows and throws for letters that it does not have.
    [[nodiscard]] std::string ConvertToUTF8(const std::filesystem::path& path);

    // Writes something else instead of a folder in a text that another library made. It finds the folder however its slashes
    // and its English letters are written, because Windows does not tell them apart.
    [[nodiscard]] std::string ReplaceFolder(std::string_view text, std::string_view folder, std::string_view replacement);
}
