#pragma once

#include <filesystem>
#include <string>

namespace SmallCaliber::Core
{
    // For messages. path.string() uses the code page of Windows and throws for letters that it does not have.
    [[nodiscard]] std::string ConvertToUTF8(const std::filesystem::path& path);
}
