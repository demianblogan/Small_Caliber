#include "Core/Files/ProjectDirectory.h"

#include <system_error>

namespace SmallCaliber::Core
{
    std::filesystem::path FindProjectDirectory(const std::filesystem::path& start)
    {
        // The root of a drive is its own parent, there the search ends.
        for (std::filesystem::path directory = start; !directory.empty(); directory = directory.parent_path())
        {
            std::error_code error;
            if (std::filesystem::exists(directory / "CMakePresets.json", error))
                return directory;

            if (directory == directory.parent_path())
                break;
        }

        return {};
    }
}
