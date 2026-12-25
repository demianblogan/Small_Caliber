#include "Core/Files/Path.h"

namespace SmallCaliber::Core
{
    std::string ConvertToUTF8(const std::filesystem::path& path)
    {
        const std::u8string text = path.generic_u8string();

        return std::string(text.begin(), text.end());
    }
}
