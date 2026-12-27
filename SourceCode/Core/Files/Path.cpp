#include "Core/Files/Path.h"

#include <algorithm>

namespace SmallCaliber::Core
{
    namespace
    {
        bool AreSameInPath(char first, char second) noexcept
        {
            const auto simplify = [](char letter)
            {
                if (letter == '\\')
                    return '/';

                return letter >= 'A' && letter <= 'Z' ? static_cast<char>(letter - 'A' + 'a') : letter;
            };

            return simplify(first) == simplify(second);
        }
    }

    std::string ConvertToUTF8(const std::filesystem::path& path)
    {
        const std::u8string text = path.generic_u8string();

        return std::string(text.begin(), text.end());
    }

    std::string ReplaceFolder(std::string_view text, std::string_view folder, std::string_view replacement)
    {
        std::string result;
        while (!folder.empty())
        {
            const auto found = std::ranges::search(text, folder, AreSameInPath);
            if (found.empty())
                break;

            const auto start = static_cast<std::size_t>(found.begin() - text.begin());
            result += text.substr(0, start);
            result += replacement;
            text.remove_prefix(start + folder.size());
        }
        result += text;

        return result;
    }
}
