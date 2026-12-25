#pragma once

#include <filesystem>

namespace SmallCaliber::Platform
{
    // The folder of the running program. Files are found from it and not from the current directory, which depends on
    // how the program was started. Empty if Windows does not tell it.
    [[nodiscard]] std::filesystem::path GetExecutableDirectory();
}
